// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_find.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/toolchains_find.c
//
// Its cases come from the first suite test_toolchains.
//
// test_toolchains.c: a login shell's PATH is read; the jobs need git, bash and python; a tree uses only the tools its
// files call for; what each search found is stored for the next, and a changed PATH searches again; the manifest reads
// and each id is one tool; the reader adds and removes toolchains and groups; a star matches any run and versions sort
// as numbers; a folder on the PATH is not added twice; a tool in a chosen folder is found there first; and the PATH a
// step runs with begins with the folders put ahead of it
//
// The source compiles here too. Its own cases run over the case's manifest, environment, tree, choices and PATH, and
// a version command runs in the shell
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/machine/report.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----
//
// Each stand-in hands its call to the tree's own part, as the four cases of the first suite need. A case gives it a
// part of its own

// the manifest of the case, NULL for the tree's own
static const char *s_manifest;

static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    if (s_manifest == NULL)
    {
        return cli_toolchains_json_nodes_more.manifest(args);
    }
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = args->json_out,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = args->json_out,
                      .text = s_manifest, .size = CLI_UNITY_LENGTH(s_manifest), .nodes_more = args->nodes_more,
                      .text_more = args->text_more, .err_msg = &err_msg, .owner = g_cli_toolchains_owner);
}

// The environment of the case, where it gives one: ORIOR_SH names the shell, and ORIOR_NOWHERE a program that is not
// there. Each other name is the tree's own
static int s_environment_own;

static int environment_read_given(const QueryNameValueCtx *args)
{
    static const char *const s_names[2][2] = {{"ORIOR_SH", "/bin/sh"}, {"ORIOR_NOWHERE", "/nonexistent/orior/tool"}};
    for (unsigned int at = 0u; s_environment_own && (at < 2u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->name, .cap = CLI_NAME_MAX_LEN, .other = s_names[at][0], .other_cap = CLI_NAME_MAX_LEN}))
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_names[at][1], .cap = args->capacity});
            return 1;
        }
    }
    return query_name_value_internal.environment_read(args);
}

// A case that runs a version command, or finds a tool by ORIOR_SH, needs /bin/sh, a POSIX shell. Windows has none,
// and the case ignores itself there
static void shell_needed(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case runs /bin/sh, which Windows lacks");
#endif
}

// the tree's own Python, NULL for none, where the case gives the tree's environment
static int s_tree_own;
static const char *s_tree_python;

static int environment_given(const CliToolchainsCfg *args)
{
    if (!s_tree_own)
    {
        return cli_toolchains_table.environment(args);
    }
    memor.set(&(MemoriaCfg){.dst = args->environment_out, .val = 0, .bytes = sizeof(*args->environment_out)});
    if (s_tree_python != NULL)
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = args->environment_out->python, .src = s_tree_python, .cap = CLI_PATH_MAX_LEN});
    }
    args->environment_out->has_python = s_tree_python != NULL;
    return 1;
}

// the found cache: the tree's own, or one that the case says holds every tool or none
#define CACHE_TREE 0u
#define CACHE_NONE 1u
#define CACHE_ALL 2u
static unsigned int s_cache;

static int found_cache_given(const CliToolchainsIdCtx *args)
{
    if (s_cache == CACHE_TREE)
    {
        return cli_toolchains_id_internal.found_cache(args);
    }
    return s_cache == CACHE_ALL;
}

// The reader's chosen folder, where the case gives one, NULL for none. Then whether the reader added a tool
static int s_chosen_own;
static const char *s_chosen;
static int s_added;

static int choose_given(const CliToolchainsIdFolderCfg *args)
{
    if (!s_chosen_own)
    {
        return cli_toolchains_id_folder.choose(args);
    }
    if (s_chosen != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder, .src = s_chosen, .cap = CLI_PATH_MAX_LEN});
    }
    return s_chosen != NULL;
}

static int add_given(const CliToolchainsIdFolderCfg *args)
{
    return s_chosen_own ? s_added : cli_toolchains_id_folder.add(args);
}

// the PATH's folders, the case's where it gives a count of them, ~0 for the tree's own
static char s_path[4][CLI_PATH_MAX_LEN];
static unsigned int s_path_count;

static char (*path_allocated_given(unsigned int *count, const CellOwner *owner)) [CLI_PATH_MAX_LEN] {
    if (s_path_count == ~0u)
    {
        return cli_toolchains_path_allocated(count, owner);
    }
    char (*const folders)[CLI_PATH_MAX_LEN] = g_platform_guard->temporary_buf_alloc(sizeof(s_path), owner);
    memor.cpy(&(MemoriaCfg){.dst = folders, .src = s_path, .bytes = sizeof(s_path)});
    *count = s_path_count;
    return folders;
}

// A run of a version command. The system refuses its start where the case says. Its patience runs out at 100 ms where
// the case says, so that a command that never ends stops soon
static int s_spawn_refused;
static int s_patience_short;

static int run_result_within_given(const CliWordsCtx *args)
{
    // a version command runs below the reader's work
    TEST_ASSERT_EQUAL_UINT(PLATFORM_PRIORITY_GUEST, args->priority);
    if (s_spawn_refused)
    {
        mmgr_line_put(args->err_msg, "no process could be made");
        return 0;
    }
    CliWordsCtx run = *args;
    run.milliseconds_u64 = s_patience_short ? 100ULL : args->milliseconds_u64;
    return cli_words_internal.run_result_within(&run);
}

// a page opened: never the system's browser. The case says whether it opens, and the record holds its address
static int s_page_opens;
static char s_opened[CLI_PATH_MAX_LEN];

static int open_url_given(const CliReportErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_opened, .src = args->url, .cap = sizeof(s_opened)});
    if (!s_page_opens)
    {
        mmgr_line_put(args->err_msg, "no browser");
    }
    return s_page_opens;
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};
static const QueryNameValueNs s_test_environment = {.environment_read = environment_read_given};
static const CliToolchainsNs s_test_tree = {.environment = environment_given};
static const CliToolchainsIdNsTable s_test_cache = {.found_cache = found_cache_given};
static const CliToolchainsIdFolderNs s_test_chosen = {.choose = choose_given, .add = add_given};
static const CliReportErrMsgNs s_test_report = {.open_url = open_url_given};
static const CliWordsNs s_test_words = {.run_result_within = run_result_within_given,
                                        .run_result_free = cli_run_result_free};

// the source compiled here, with the case's manifest, environment, tree, cache, choices, PATH, version runs and pages
#define cli_toolchains_json_nodes_more s_test_manifest
#define query_name_value_internal s_test_environment
#define cli_toolchains_table s_test_tree
#define cli_toolchains_id_internal s_test_cache
#define cli_toolchains_id_folder s_test_chosen
#define cli_toolchains_path_allocated path_allocated_given
#define cli_words_internal s_test_words
#define cli_report_err_msg s_test_report
#include "ui/cli/src/toolchains/toolchains_find.c"
#undef cli_toolchains_json_nodes_more
#undef query_name_value_internal
#undef cli_toolchains_table
#undef cli_toolchains_id_internal
#undef cli_toolchains_id_folder
#undef cli_toolchains_path_allocated
#undef cli_words_internal
#undef cli_report_err_msg

static char s_out[1u << 18u];

static int s_home_set;

// whether a tree of Python files alone contains a file of the name or the ending `type`
static int python_tree_contains(const CliEachTypeCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = ".py", .cap = CLI_POOL_BYTES});
}

// whether the check reported that the tree uses tool `id` of its array `tools`
static int tool_used(const CliJson *json, unsigned int tools, const char *id)
{
    for (unsigned int tool = json->node[tools].first; tool != CLI_JSON_NONE; tool = json->node[tool].next)
    {
        const char *const named =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = tool, .name = "id"),
                       .length_pointer = NULL);
        if ((named != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = named, .other = id, .cap = CLI_POOL_BYTES}))
        {
            return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                              .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                 .json_read = json, .object = tool, .name = "used"),
                              .type = CFG_JSON_TRUE);
        }
    }
    return 0;
}

void setUp(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    s_manifest = NULL;
    s_environment_own = 0;
    s_tree_own = 0;
    s_tree_python = NULL;
    s_cache = CACHE_TREE;
    s_chosen_own = 0;
    s_chosen = NULL;
    s_added = 0;
    s_path_count = ~0u;
    s_patience_short = 0;
    s_page_opens = 1;
    s_opened[0] = '\0';
    s_spawn_refused = 0;
    if (!s_home_set)
    {
        s_home_set = 1;
        cli_unity_folder("toolchains_home", home);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    }
}

void tearDown(void)
{
}

void test_a_tree_of_python_files_uses_pythons_tools_and_the_tools_the_jobs_need(void)
{
    unsigned int tools = CLI_JSON_NONE;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = python_tree_contains,
               .context_read = NULL, .out = &out);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &tools);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                .node = tools, .type = CFG_JSON_ARRAY));
    TEST_ASSERT_TRUE(tool_used(json, tools, "black"));
    TEST_ASSERT_TRUE(tool_used(json, tools, "ruff"));
    TEST_ASSERT_TRUE(tool_used(json, tools, "git"));
}

void test_a_tree_uses_no_tool_whose_files_it_does_not_contain(void)
{
    unsigned int tools = CLI_JSON_NONE;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = python_tree_contains,
               .context_read = NULL, .out = &out);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &tools);
    TEST_ASSERT_FALSE(tool_used(json, tools, "lean"));
    TEST_ASSERT_FALSE(tool_used(json, tools, "rust"));
    TEST_ASSERT_FALSE(tool_used(json, tools, "docker"));
}

void test_with_no_tree_open_only_the_tools_the_jobs_need_are_used(void)
{
    unsigned int tools = CLI_JSON_NONE;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &tools);
    TEST_ASSERT_FALSE(tool_used(json, tools, "black"));
    TEST_ASSERT_TRUE(tool_used(json, tools, "python"));
}

void test_a_changed_path_searches_again(void)
{
    static const char s_other[1][CLI_PATH_MAX_LEN] = {"/a/folder/put/on/the/path"};
    CliFound found;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_toolchains_id_internal.found_cache, CliToolchainsIdCtx, .id = "git",
                                 .path_callback = s_other, .count = 1u, .found = &found));
}

// ---- the cases of the case's own manifest ----

// The tools of the search and the check. A tool by its variable, one in the PATH's folders past one that its notIn
// names and one that lacks what it contains, and Python. Then a tool with no version, one with no id or name, one
// with no id, one with a plain page, and a bare one
static const char s_tools[] =
    "[{\"id\":\"fake\",\"name\":\"Fake\",\"group\":\"g\",\"for\":\"f\",\"env\":\"ORIOR_SH\",\"programs\":[\"fake\"],"
    "\"version\":[\"-c\",\"echo Fake tool; echo version 1.2.3\"],\"install\":{\"any\":\"https://fake.example/\"},"
    "\"setup\":{\"any\":\"echo set up\"},\"uses\":[7,\"*.fk\"],\"formats\":[\"fk\"]},"
    "{\"id\":\"pathy\",\"name\":\"Pathy\",\"programs\":[7,\"pathy\"],\"notIn\":[7,\"skipme\",\"zzzz\"],\"contains\":"
    "\"inner\","
    "\"version\":[\"-c\",\"true\"],\"needed\":true},"
    "{\"id\":\"python\",\"programs\":[\"python-none\"],\"uses\":[\"py\",\"*.py\"]},"
    "{\"id\":\"quiet\",\"env\":\"ORIOR_SH\"},{\"env\":\"ORIOR_NOWHERE\",\"version\":[\"-v\"]},"
    "{\"name\":\"No id\",\"programs\":\"one\"},"
    "{\"id\":\"plain\",\"install\":{\"any\":\"http://plain.example/\"}},"
    "{\"id\":\"bare\",\"programs\":[\"bare-none\"]}]";

// the tools whose version commands print what each case reads, each run by the shell. A tool by a program that is not
// there, and one whose manifest has no version command. The long line takes its text at the start of the case
static char s_versions[1024];

// the folders of the case: the PATH's three, the chosen one and the tree's
static char s_folder[CLI_PATH_MAX_LEN];

// A program file of `name` in `folder`, with the ending a program's name takes on this system. The search finds a
// program by its name and that ending
static void program_written(const char *folder, const char *name)
{
    char file[CLI_NAME_MAX_LEN];
    VerbaLinea line = {file, sizeof(file), 0ULL};
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, g_cli_system_facts.program_end);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    cli_unity_file(folder, file, "");
}

// each case of the case's own manifest: every stand-in takes its part
static void own(const char *manifest)
{
    s_manifest = manifest;
    s_environment_own = 1;
    s_tree_own = 1;
    s_cache = CACHE_NONE;
    s_chosen_own = 1;
    // the PATH: a folder that notIn names, one that lacks what pathy contains, and one with pathy and inner
    char skipped[CLI_PATH_MAX_LEN];
    char bare[CLI_PATH_MAX_LEN];
    char good[CLI_PATH_MAX_LEN];
    char inner[CLI_PATH_MAX_LEN];
    cli_unity_folder("toolchains_find/skipme", skipped);
    cli_unity_folder("toolchains_find/bare", bare);
    cli_unity_folder("toolchains_find/good", good);
    cli_unity_folder("toolchains_find/good/inner", inner);
    program_written(skipped, "pathy");
    program_written(bare, "pathy");
    program_written(good, "pathy");
    // first a folder whose path with what pathy contains passes a path's room
    memor.set(&(MemoriaCfg){.dst = s_path[0], .val = 'l', .bytes = CLI_PATH_MAX_LEN - 2u});
    s_path[0][0] = '/';
    s_path[0][CLI_PATH_MAX_LEN - 2u] = '\0';
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_path[1], .src = skipped, .cap = CLI_PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_path[2], .src = bare, .cap = CLI_PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_path[3], .src = good, .cap = CLI_PATH_MAX_LEN});
    s_path_count = 4u;
    cli_unity_folder("toolchains_find/chosen", s_folder);
    program_written(s_folder, "fake");
}

// the tool `id` of the manifest `text` found: its state, with the found tool into `found`
static const char *found_of(const char *text, const char *id, CliFound *found)
{
    unsigned int root = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &root);
    unsigned int tool = json->node[root].first;
    for (; tool != CLI_JSON_NONE; tool = json->node[tool].next)
    {
        const char *const named =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = tool, .name = "id"),
                       .length_pointer = NULL);
        // the tool with no id has no name to match
        if ((named != NULL) && cellul.eq(&(CatenaFinitaCfg){
                                   .src = named, .cap = CLI_NAME_MAX_LEN, .other = id, .other_cap = CLI_NAME_MAX_LEN}))
        {
            break;
        }
    }
    cli_toolchains_find(&(CliToolchainsJsonCfg){
        .json = json, .count = s_path_count, .tool = tool, .path_callback = s_path, .found = found});
    return found->state;
}

void test_a_tool_is_found_by_its_variable_its_trees_python_its_chosen_folder_or_the_path(void)
{
    own(s_tools);
    CliFound found;
    TEST_ASSERT_EQUAL_STRING("env", found_of(s_tools, "fake", &found));
    TEST_ASSERT_EQUAL_STRING("/bin/sh", found.program);
    TEST_ASSERT_EQUAL_STRING("/bin", found.folder);
    s_tree_python = "/tree/.venv/bin/python";
    TEST_ASSERT_EQUAL_STRING("tree", found_of(s_tools, "python", &found));
    TEST_ASSERT_EQUAL_STRING("/tree/.venv/bin/python", found.program);
    // a tree with no Python of its own, and a cache that holds the tool
    s_tree_python = NULL;
    TEST_ASSERT_EQUAL_STRING("missing", found_of(s_tools, "python", &found));
    s_cache = CACHE_ALL;
    TEST_ASSERT_EQUAL_STRING("missing", found_of(s_tools, "bare", &found));
    s_cache = CACHE_NONE;
    // pathy in the PATH: past the folder that notIn names and the one that lacks inner
    TEST_ASSERT_EQUAL_STRING("path", found_of(s_tools, "pathy", &found));
    // the folder good, then a separator of this system, then pathy
    const char *const named = cellul.find(&(CatenaFinitaCfg){
        .src = found.program, .cap = CLI_PATH_MAX_LEN, .other = "good", .other_cap = CLI_PATH_MAX_LEN});
    TEST_ASSERT_NOT_NULL(named);
    TEST_ASSERT_NOT_NULL(cellul.chr(
        &(CatenaFinitaCfg){.src = g_cli_system_facts.path_separators, .cap = CLI_POOL_BYTES, .byte = named[4]}));
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = named + 5, .other = "pathy", .bytes = 5u}));
    // a chosen folder that holds the program, and one that does not
    s_chosen = s_folder;
    TEST_ASSERT_EQUAL_STRING("missing", found_of(s_tools, "bare", &found));
    s_environment_own = 0;
    TEST_ASSERT_EQUAL_STRING("chosen", found_of(s_tools, "fake", &found));
    // the search finds no tool where the manifest has none of the id
    TEST_ASSERT_EQUAL_STRING("missing", found_of(s_tools, "nothing", &found));
}

void test_the_check_writes_each_tool_with_its_marks_and_the_version_of_each_tool_found(void)
{
    shell_needed();
    own(s_tools);
    s_added = 1;
    s_chosen = s_folder;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 1, .seen = python_tree_contains,
               .context_read = NULL, .out = &out);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&out));
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"fake\",\"name\":\"Fake\",\"group\":\"g\",\"for\":\"f\",\"programs\":[\"fake\"]",
                             s_out);
    CLI_TEST_ASSERT_CONTAINS("\"formats\":[\"fk\"],\"state\":\"env\"", s_out);
    CLI_TEST_ASSERT_CONTAINS("\"setup\":true,\"versioned\":true,\"needed\":false,\"added\":true,\"used\":true,"
                             "\"version\":\"version 1.2.3\"",
                             s_out);
    // pathy's version command prints nothing, and so it has no version
    CLI_TEST_ASSERT_CONTAINS("\"needed\":true,\"added\":true,\"used\":true}", s_out);
    // the tool with no id: its programs are no list, and nothing marks it added
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"\",\"name\":\"No id\"", s_out);
    CLI_TEST_ASSERT_CONTAINS("\"programs\":\"one\"", s_out);
    // with no tool added and no tree, the check uses the needed tools alone
    s_added = 0;
    out.at = 0ULL;
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&out));
    CLI_TEST_ASSERT_CONTAINS("\"setup\":false,\"versioned\":false,\"needed\":false,\"added\":false,\"used\":false}",
                             s_out);
    // with no tool added, a tree of Python files uses Python by its *.py, and Fake by none of its uses
    out.at = 0ULL;
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = python_tree_contains,
               .context_read = NULL, .out = &out);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&out));
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"python\"", s_out);
    // a manifest that is no list checks no tool
    own("{}");
    out.at = 0ULL;
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&out));
    TEST_ASSERT_EQUAL_STRING("[]", s_out);
}

// the version of the tool `id` asked for: what the call returns, with the version or why in s_why
static char s_why[CLI_PATH_MAX_LEN];

static int version_of(const char *id)
{
    VerbaLinea out = {s_why, sizeof(s_why), 0ULL};
    const int done = cli_toolchains_version(&(CliToolchainsIdErrMsgCfg){.id = id, .err_msg = &out, .out = &out});
    (void)mmgr_line_finish(&out);
    return done;
}

// The manifest of the version cases. A line of 130 two-byte characters checks the cut. The huge one prints more than
// a pipe holds at its default size, 256 KiB on the Pi 5. It thus ends only where the run reads it as it comes
static void versions_own(void)
{
    VerbaLinea line = {s_versions, sizeof(s_versions), 0ULL};
    mmgr_line_put(
        &line, "[{\"id\":\"dotted\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"echo Fake tool; echo version 1.2.3\"]},"
               "{\"id\":\"first\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"echo; echo '  first line  '; echo 'ab12 "
               "v1.x'\"]},"
               "{\"id\":\"nul\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"printf abc; head -c 1 /dev/zero\"]},"
               "{\"id\":\"empty\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"true\"]},"
               "{\"id\":\"errors\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"echo 4.5.6 >&2\"]},"
               "{\"id\":\"huge\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"yes a | head -c 300000\", 7]},"
               "{\"id\":\"sleeps\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"sleep 30\"]},"
               "{\"id\":\"absent\",\"env\":\"ORIOR_NOWHERE\",\"version\":[\"-v\"]},"
               "{\"id\":\"unasked\",\"env\":\"ORIOR_SH\"},"
               "{\"id\":\"lost\",\"programs\":[\"lost-none\"],\"version\":[\"-v\"]},"
               "{\"id\":\"long\",\"env\":\"ORIOR_SH\",\"version\":[\"-c\",\"echo ");
    for (unsigned int at = 0u; at < 130u; at += 1u)
    {
        mmgr_line_put(&line, "\xc3\xa9");
    }
    mmgr_line_put(&line, "\"]}]");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    own(s_versions);
}

void test_a_version_is_the_first_line_with_a_dotted_number_else_the_first_line_cut_to_120_characters(void)
{
    shell_needed();
    versions_own();
    TEST_ASSERT_TRUE(version_of("dotted"));
    TEST_ASSERT_EQUAL_STRING("version 1.2.3", s_why);
    TEST_ASSERT_TRUE(version_of("first"));
    TEST_ASSERT_EQUAL_STRING("first line", s_why);
    TEST_ASSERT_TRUE(version_of("nul"));
    TEST_ASSERT_EQUAL_STRING("abc", s_why);
    TEST_ASSERT_TRUE(version_of("errors"));
    TEST_ASSERT_EQUAL_STRING("4.5.6", s_why);
    TEST_ASSERT_TRUE(version_of("huge"));
    TEST_ASSERT_EQUAL_STRING("a", s_why);
    TEST_ASSERT_TRUE(version_of("long"));
    TEST_ASSERT_EQUAL_UINT64(240ULL, CLI_UNITY_LENGTH(s_why));
}

void test_a_version_that_cannot_be_asked_says_why(void)
{
    shell_needed();
    // each of these tools has no name in the manifest, and its id names it in why
    versions_own();
    static const char *const s_failing[4] = {"empty", "unasked", "lost", "absent"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_FALSE(version_of(s_failing[at]));
        CLI_TEST_ASSERT_CONTAINS(s_failing[at], s_why);
    }
    TEST_ASSERT_FALSE(version_of("nowhere"));
    s_spawn_refused = 1;
    TEST_ASSERT_FALSE(version_of("dotted"));
    s_spawn_refused = 0;
    s_patience_short = 1;
    TEST_ASSERT_FALSE(version_of("sleeps"));
    CLI_TEST_ASSERT_CONTAINS("sleeps", s_why);
}

// ---- where a tool is, its setup and its page ----

void test_a_tools_folder_and_a_program_beside_it_are_where_the_search_found_it(void)
{
    shell_needed();
    own(s_tools);
    char folder[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(cli_toolchains_found_folder(&(CliToolchainsIdFolderCfg){.id = "fake", .folder = folder}));
    TEST_ASSERT_EQUAL_STRING("/bin", folder);
    TEST_ASSERT_FALSE(cli_toolchains_found_folder(&(CliToolchainsIdFolderCfg){.id = "bare", .folder = folder}));
    TEST_ASSERT_FALSE(cli_toolchains_found_folder(&(CliToolchainsIdFolderCfg){.id = "nowhere", .folder = folder}));
    char where[CLI_PATH_MAX_LEN];
    VerbaLinea out = {where, sizeof(where), 0ULL};
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_TRUE(
        cli_toolchains_where(&(CliToolchainsIdProgramCfg){.id = "fake", .out = &out, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(cli_toolchains_where(
        &(CliToolchainsIdProgramCfg){.id = "fake", .program = "sh", .out = &out, .err_msg = &err_msg}));
    TEST_ASSERT_FALSE(cli_toolchains_where(
        &(CliToolchainsIdProgramCfg){.id = "fake", .program = "no-such-program", .out = &out, .err_msg = &err_msg}));
    TEST_ASSERT_FALSE(
        cli_toolchains_where(&(CliToolchainsIdProgramCfg){.id = "bare", .out = &out, .err_msg = &err_msg}));
    TEST_ASSERT_FALSE(
        cli_toolchains_where(&(CliToolchainsIdProgramCfg){.id = "nowhere", .out = &out, .err_msg = &err_msg}));
}

// a tool's setup line or install page asked for with `call`: what it returns, with its text or why in s_why
static int asked(int (*call)(const CliToolchainsIdErrMsgCfg *), const char *id)
{
    VerbaLinea out = {s_why, sizeof(s_why), 0ULL};
    const int done = call(&(CliToolchainsIdErrMsgCfg){.id = id, .err_msg = &out, .out = &out});
    (void)mmgr_line_finish(&out);
    return done;
}

void test_a_tools_setup_line_and_its_install_page_are_its_systems_or_none(void)
{
    own(s_tools);
    TEST_ASSERT_TRUE(asked(cli_toolchains_setup_line, "fake"));
    TEST_ASSERT_EQUAL_STRING("echo set up", s_why);
    TEST_ASSERT_FALSE(asked(cli_toolchains_setup_line, "pathy"));
    CLI_TEST_ASSERT_CONTAINS("Pathy", s_why);
    TEST_ASSERT_FALSE(asked(cli_toolchains_setup_line, "bare"));
    CLI_TEST_ASSERT_CONTAINS("bare", s_why);
    TEST_ASSERT_FALSE(asked(cli_toolchains_setup_line, "nowhere"));
    // the page: opened, a browser that refuses, a page that is not https, and none
    s_page_opens = 1;
    TEST_ASSERT_TRUE(asked(cli_toolchains_open_install, "fake"));
    TEST_ASSERT_EQUAL_STRING("https://fake.example/", s_opened);
    s_page_opens = 0;
    TEST_ASSERT_FALSE(asked(cli_toolchains_open_install, "fake"));
    TEST_ASSERT_FALSE(asked(cli_toolchains_open_install, "plain"));
    CLI_TEST_ASSERT_CONTAINS("http://plain.example/", s_why);
    TEST_ASSERT_FALSE(asked(cli_toolchains_open_install, "pathy"));
    CLI_TEST_ASSERT_CONTAINS("Pathy", s_why);
    TEST_ASSERT_FALSE(asked(cli_toolchains_open_install, "bare"));
    TEST_ASSERT_FALSE(asked(cli_toolchains_open_install, "nowhere"));
}

void test_an_install_page_past_a_paths_room_opens_nothing_and_one_that_fits_opens(void)
{
    static char s_long[CLI_PATH_MAX_LEN * 2u];
    for (unsigned int extra = 0u; extra < 2u; extra += 1u)
    {
        // a page of CLI_PATH_MAX_LEN bytes, then one byte shorter
        VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
        mmgr_line_put(&line, "[{\"id\":\"long\",\"install\":{\"any\":\"https://");
        for (unsigned int at = 8u + extra; at < CLI_PATH_MAX_LEN; at += 1u)
        {
            mmgr_line_ch(&line, 'p');
        }
        mmgr_line_put(&line, "\"}}]");
        (void)mmgr_line_finish(&line);
        own(s_long);
        s_page_opens = 1;
        s_opened[0] = '\0';
        TEST_ASSERT_EQUAL_INT(extra, asked(cli_toolchains_open_install, "long"));
        if (extra == 0u)
        {
            TEST_ASSERT_EQUAL_STRING("long has an install page longer than impero opens", s_why);
            TEST_ASSERT_EQUAL_STRING("", s_opened);
        }
        else
        {
            TEST_ASSERT_EQUAL_UINT64(CLI_PATH_MAX_LEN - 1u,
                                     cellul.len(&(CatenaFinitaCfg){.src = s_opened, .cap = CLI_PATH_MAX_LEN}));
        }
    }
}

void test_a_release_with_no_tree_lets_the_paths_folders_go(void)
{
    (void)cli_toolchains_find_path();
    cli_toolchains_find_release(&(CliToolchainsJsonCtx){.json = NULL});
    TEST_ASSERT_NULL(g_cli_toolchains_path);
}
