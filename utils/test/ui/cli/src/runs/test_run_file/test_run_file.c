// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_run_file.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/run_file.c
//
// Its cases come from the first suite test_run_file.
//
// test_run_file.c: running a file: a path is quoted for the shell, every run line of the toolchain manifest closes its
// placeholders, and a language with no run line is refused
#include "includes/base/pool/pool.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/runs/run_file.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take the manifest and the search of a toolchain's program. They also take the search of
// a program in a folder and the make of a folder. Where s_stand is 0, each calls the tree's own, and the first
// suite's cases run as they did

// whether the stand-ins answer, and the manifest's text
static int s_stand;
static const char *s_manifest;
// the program that the search finds for the toolchain of the id `s_found_id`, EMBED_NULL where it finds none
static const char *s_found_id;
static const char *s_found_program;
// the one program that a folder holds, EMBED_NULL for none, and whether the make of a folder fails
static const char *s_folder_program;
static int s_folder_refused;

static unsigned int manifest_given(const ToolchainsJsonNodesMoreCfg *args)
{
    if (!s_stand || (s_manifest == EMBED_NULL))
    {
        return toolchains_manifest(args);
    }
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json_out,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned long long size = CLI_UNITY_LENGTH(s_manifest);
    const unsigned int tokens_max =
        EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = s_manifest, .size = size) + 1u;
    CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens_max * EMBED_SIZEOF(CfgJsonToken), g_toolchains_owner);
    TEST_ASSERT_NOT_NULL(tokens);
    TEST_ASSERT_TRUE(EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = args->json_out,
                                .nodes_max = tokens_max + 1u, .text_max = size + 1ULL, .owner = g_toolchains_owner));
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = args->json_out,
                   .text = s_manifest, .size = size, .tokens = tokens, .tokens_max = tokens_max, .err_msg = &err_msg);
    g_platform_guard->buf_release(tokens, g_toolchains_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(JSON_NONE, root);
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json_out, .object = root,
                      .name = "tools");
}

static const ToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};

static void find_given(const ToolchainsJsonCfg *args)
{
    if (!s_stand)
    {
        toolchains_find(args);
        return;
    }
    memor.set(&(MemoriaCfg){.dst = args->found, .val = 0, .bytes = EMBED_SIZEOF(*args->found)});
    const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = args->json, .object = args->tool, .name = "id"),
                                      .length_pointer = EMBED_NULL);
    if ((s_found_program != EMBED_NULL) && (id != EMBED_NULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = id, .other = s_found_id, .cap = POOL_BYTES}))
    {
        args->found->has_program = 1;
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->program, .src = s_found_program, .cap = PATH_MAX_LEN});
    }
}

static const ToolchainsJsonNs s_test_find = {.find = find_given};

static int program_in_given(const ToolchainsDirCfg *args)
{
    if (!s_stand)
    {
        return toolchains_program_in(args);
    }
    if ((s_folder_program == EMBED_NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->names[0], .other = s_folder_program, .cap = POOL_BYTES}))
    {
        return 0;
    }
    VerbaLinea path = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, "/bin/");
    mmgr_line_put(&path, s_folder_program);
    (void)mmgr_line_finish(&path);
    return 1;
}

static const ToolchainsDirNs s_test_dir = {.program_in = program_in_given};

static int folder_given(const QueryFolderContextCtx *args)
{
    if (s_stand && s_folder_refused)
    {
        return 0;
    }
    return query_folder_init(args);
}

static const QueryFolderContextNs s_test_folder = {.folder_init = folder_given, .run_start = query_run_start};

// the source compiled here, with the test's manifest, searches and folders
#define toolchains_json_nodes_more s_test_manifest
#define toolchains_json s_test_find
#define toolchains_dir s_test_dir
#define query_folder_context_internal s_test_folder
#include "ui/cli/src/runs/run_file.c"
#undef toolchains_json_nodes_more
#undef toolchains_json
#undef toolchains_dir
#undef query_folder_context_internal

void setUp(void)
{
    cli_unity_begun();
    s_stand = 0;
    s_manifest = EMBED_NULL;
    s_found_id = EMBED_NULL;
    s_found_program = EMBED_NULL;
    s_folder_program = EMBED_NULL;
    s_folder_refused = 0;
}

void tearDown(void)
{
}

void test_a_path_is_quoted_for_the_shell(void)
{
    char quoted[256];
    VerbaLinea line = {quoted, EMBED_SIZEOF(quoted), 0ULL};
    EMBED_CALL(cli_run_file.quote, CliRunFileCfg, .out = &line, .path = "a b/it's.py");
    CLI_TEST_ASSERT_TEXT("'a b/it'\\''s.py'", quoted, line.at);
}

void test_a_language_with_no_run_line_is_refused(void)
{
    char why[1024];
    char run_result[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {run_result, EMBED_SIZEOF(run_result), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_run_file.line, CliRunFileCfg, .root = ".", .path = "a.json", .language = "json",
                                 .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("no way to run", why);
}

// ---- a manifest of the case's own: the ways to run a file, its names filled in, and the failures ----

static char s_tree[PATH_MAX_LEN];
static char s_why[2048];
static char s_ran[8192];

// the file `path` of `language` run in the tree s_tree: whether the call gave a line, its answer into s_ran and why
// into s_why
static int ran(const char *path, const char *language)
{
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    VerbaLinea out = {s_ran, EMBED_SIZEOF(s_ran), 0ULL};
    const int done = cli_run_file_line(
        &(CliRunFileCfg){.root = s_tree, .path = path, .language = language, .out = &out, .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    (void)mmgr_line_finish(&out);
    return done;
}

// the stand-ins on, with the manifest `manifest` and the tree of the case
static void manifest_given_as(const char *manifest)
{
    s_stand = 1;
    s_manifest = manifest;
    cli_unity_folder("run_file_tree", s_tree);
}

void test_each_name_of_a_line_fills_in_from_the_file_the_toolchain_and_its_folder(void)
{
    manifest_given_as("{\"tools\":[{\"id\":\"t\",\"name\":\"Tee\",\"runs\":{\"zz.zz\":"
                      "\"{program} {file} {path} {dir} {stem} {out} {helper}\"}}]}");
    s_found_id = "t";
    s_found_program = "/opt/t/bin/tee";
    s_folder_program = "helper";
    TEST_ASSERT_TRUE(ran("src\\a.ZZ", "zz"));
    CLI_TEST_ASSERT_CONTAINS("'/opt/t/bin/tee' 'src/a.ZZ' src/a.ZZ 'src' a ", s_ran);
    CLI_TEST_ASSERT_CONTAINS("/build/run/a", s_ran);
    CLI_TEST_ASSERT_CONTAINS("'/bin/helper'", s_ran);
    CLI_TEST_ASSERT_CONTAINS("\"tool\":\"Tee\"", s_ran);
    // a file with no folder fills {dir} with the tree, and a toolchain with no name gives the line an empty one
    manifest_given_as("{\"tools\":[{\"id\":\"t\",\"runs\":{\"zz\":\"{dir}\"}}]}");
    TEST_ASSERT_TRUE(ran("a", "zz"));
    CLI_TEST_ASSERT_CONTAINS("\"tool\":\"\"", s_ran);
}

void test_a_name_no_folder_holds_an_open_brace_and_a_folder_not_made_fail_the_line(void)
{
    s_found_id = "t";
    s_found_program = "tee";
    // a program in no folder, and a name that its folder does not hold
    manifest_given_as("{\"tools\":[{\"id\":\"t\",\"name\":\"Tee\",\"runs\":{\"zz\":\"{missing}\"}}]}");
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    CLI_TEST_ASSERT_CONTAINS("missing", s_why);
    // the call cuts a key past a name's room to it, and no folder holds it
    static char s_long[NAME_MAX_LEN + 64u];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, "{\"tools\":[{\"id\":\"t\",\"runs\":{\"zz\":\"{");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'k');
    }
    mmgr_line_put(&line, "}\"}}]}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    manifest_given_as(s_long);
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    // a brace the line does not close
    manifest_given_as("{\"tools\":[{\"id\":\"t\",\"name\":\"Tee\",\"runs\":{\"zz\":\"run {file\"}}]}");
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    CLI_TEST_ASSERT_CONTAINS("Tee", s_why);
    // the build folder that the call cannot make
    manifest_given_as("{\"tools\":[{\"id\":\"t\",\"name\":\"Tee\",\"runs\":{\"zz\":\"{out}\"}}]}");
    s_folder_refused = 1;
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("run-file.build-run-cannot-make"), s_why);
    // a tree whose build folder passes a path's room
    s_folder_refused = 0;
    memor.set(&(MemoriaCfg){.dst = s_tree, .val = 'r', .bytes = EMBED_SIZEOF(s_tree) - 1u});
    s_tree[EMBED_SIZEOF(s_tree) - 1u] = '\0';
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("run-file.build-run-cannot-make"), s_why);
}

void test_a_line_needs_a_toolchain_whose_program_the_search_finds(void)
{
    // two toolchains run the language, one of them with no name, and the search finds neither program
    manifest_given_as("{\"tools\":[{\"id\":\"a\",\"name\":\"Ay\",\"runs\":{\"zz\":\"x\"}},"
                      "{\"id\":\"b\",\"runs\":{\"zz\":\"y\"}},{\"id\":\"c\"}]}");
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    CLI_TEST_ASSERT_CONTAINS("Ay", s_why);
    // the search finds the second's program
    s_found_id = "b";
    s_found_program = "/bin/b";
    TEST_ASSERT_TRUE(ran("a.zz", "zz"));
    CLI_TEST_ASSERT_CONTAINS("y )", s_ran);
}

void test_a_file_name_splits_at_its_last_dot_but_not_at_a_dot_that_starts_it(void)
{
    const char *name = EMBED_NULL;
    unsigned long long stem = 0ULL;
    TEST_ASSERT_EQUAL_STRING("c", cli_name_split(&(RunFileCtx){.path = "dir/a.b.c", .name = &name, .stem = &stem}));
    TEST_ASSERT_EQUAL_UINT64(3ULL, stem);
    TEST_ASSERT_NULL(cli_name_split(&(RunFileCtx){.path = "dir/.bashrc", .name = &name, .stem = &stem}));
    TEST_ASSERT_EQUAL_UINT64(7ULL, stem);
    TEST_ASSERT_NULL(cli_name_split(&(RunFileCtx){.path = "..", .name = &name, .stem = &stem}));
    TEST_ASSERT_NULL(cli_name_split(&(RunFileCtx){.path = "plain", .name = &name, .stem = &stem}));
    TEST_ASSERT_EQUAL_STRING("plain", name);
}

// a manifest of more toolchains than the ways a file has room for, each a way to run "zz"
static char s_many[8192];

void test_the_ways_to_run_a_file_stop_at_their_max(void)
{
    VerbaLinea line = {s_many, EMBED_SIZEOF(s_many), 0ULL};
    mmgr_line_put(&line, "{\"tools\":[");
    for (unsigned int at = 0u; at < CLI_RUN_NAMED + 6u; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? "," : "");
        mmgr_line_put(&line, "{\"id\":\"t");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, "\",\"runs\":{\"zz\":\"r\"}}");
    }
    mmgr_line_put(&line, "]}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    manifest_given_as(s_many);
    s_found_id = "t66";
    s_found_program = "/bin/t";
    // the way of the 67th toolchain is past the max, and so the search never reaches it
    TEST_ASSERT_FALSE(ran("a.zz", "zz"));
    s_found_id = "t63";
    TEST_ASSERT_TRUE(ran("a.zz", "zz"));
}
