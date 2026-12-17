// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_envs_resolve.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/envs_resolve.c
//
// The manifest of the tools is the case's, where it gives one. The search for a tool finds the program that a case
// names, or is the tree's own. The run of Pipenv or Nix is a stand-in, which records its words and gives the output
// that a case names. The pool's temporary cells refuse the one that a case names. Each other part is the tree's own
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/cli_internal_calls.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/json_tree.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/envs.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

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

// the program that the search finds, NULL for the tree's own search
static const char *s_program;

static void find_given(const CliToolchainsJsonCfg *args)
{
    if (s_program == NULL)
    {
        cli_toolchains_json.find(args);
        return;
    }
    args->found->has_program = 1;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->program, .src = s_program, .cap = CLI_PATH_MAX_LEN});
}

// What the run got: its words and its folder, each after a `|`. Also whether it starts, its output, errors and code
static char s_ran[2048];
static int s_starts;
static const char *s_out;
static const char *s_err;
static long long s_code;

static char *run_cell(const char *text)
{
    const unsigned long long size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_runs_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = size + 1ULL});
    return cell;
}

static int run_given(const CliWordsCtx *args)
{
    VerbaLinea line = {s_ran, sizeof(s_ran), 0ULL};
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, args->settings[1].name);
    (void)mmgr_line_finish(&line);
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "no such file");
        return 0;
    }
    args->run_result->out = run_cell(s_out);
    args->run_result->out_size = CLI_UNITY_LENGTH(s_out);
    args->run_result->err = run_cell(s_err);
    args->run_result->err_size = CLI_UNITY_LENGTH(s_err);
    args->run_result->code = s_code;
    return 1;
}

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};
static const CliToolchainsJsonNs s_test_find = {.find = find_given};
static const CliWordsNs s_test_words = {.run_result_free = cli_run_result_free, .run = run_given};

// the source compiled here, with the case's manifest, search, run and cells
#define cli_toolchains_json_nodes_more s_test_manifest
#define cli_toolchains_json s_test_find
#define cli_words_internal s_test_words
#define g_platform_guard s_test_guard
#include "ui/cli/src/toolchains/envs_resolve.c"
#undef cli_toolchains_json_nodes_more
#undef cli_toolchains_json
#undef cli_words_internal
#undef g_platform_guard

// ---- the fixture ----

static char s_root[CLI_PATH_MAX_LEN];
static CliTreeEnvironment s_environment;
static char s_error[CLI_PATH_MAX_LEN * 2u];

static const char s_tools[] = "[{\"id\":\"pipenv\",\"programs\":[\"pipenv\"],\"name\":\"Pipenv\"},"
                              "{\"id\":\"nix\",\"programs\":[\"nix\"],\"name\":\"Nix\"}]";

void setUp(void)
{
    cli_unity_begun();
    s_manifest = NULL;
    s_program = NULL;
    s_ran[0] = '\0';
    s_starts = 1;
    s_out = "";
    s_err = "";
    s_code = 0LL;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    cli_unity_folder("envs_resolve", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_environment, .val = 0, .bytes = sizeof(s_environment)});
    s_error[0] = '\0';
}

void tearDown(void)
{
}

// the environment of `type` resolved at `place` of the tree: what it returns, why into s_error
static int resolved_at(const char *type, const char *place)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int done = cli_envs_resolve(&(CliEnvsRootCfg){
        .root = s_root, .type = type, .place = place, .environment = &s_environment, .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return done;
}

static int resolved(const char *type)
{
    return resolved_at(type, "");
}

// a virtual environment made at `folder` under the tree, its Python there: the Python's full path into `python`
static void venv_made(const char *folder, char *python)
{
    char root[CLI_PATH_MAX_LEN];
    char bin[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = folder, .joined = root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = g_cli_system_facts.env_bin, .joined = bin);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = bin));
    char named[CLI_NAME_MAX_LEN];
    VerbaLinea line = {named, sizeof(named), 0ULL};
    mmgr_line_put(&line, "python");
    mmgr_line_put(&line, g_cli_system_facts.program_end);
    (void)mmgr_line_finish(&line);
    cli_unity_file(bin, named, "#!");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = bin, .relative = named, .joined = python);
}

// ---- the cases ----

void test_a_tool_not_found_says_so_by_its_name_cut_to_its_room(void)
{
    static char s_json[CLI_NAME_MAX_LEN * 3u];
    VerbaLinea json = {s_json, sizeof(s_json), 0ULL};
    mmgr_line_put(&json, "[{\"id\":\"pipenv\",\"programs\":[\"orior-no-such-pipenv\"],\"name\":\"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN + 10u; at += 1u)
    {
        mmgr_line_ch(&json, 'N');
    }
    mmgr_line_put(&json, "\"}]");
    (void)mmgr_line_finish(&json);
    s_manifest = s_json;
    TEST_ASSERT_FALSE(resolved("pipenv"));
    // the name, CLI_NAME_MAX_LEN - 1 of its bytes, and then the rest of the message
    TEST_ASSERT_EQUAL_CHAR('N', s_error[CLI_NAME_MAX_LEN - 2u]);
    TEST_ASSERT_EQUAL_CHAR(':', s_error[CLI_NAME_MAX_LEN - 1u]);
    CLI_TEST_ASSERT_CONTAINS(": not found.", s_error);
}

void test_a_place_past_the_room_of_a_path_is_refused(void)
{
    static char s_place[CLI_PATH_MAX_LEN + 1u];
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        s_place[at] = 'p';
    }
    s_place[CLI_PATH_MAX_LEN] = '\0';
    TEST_ASSERT_FALSE(resolved_at("pipenv", s_place));
    TEST_ASSERT_EQUAL_CHAR('p', s_error[0]);
    TEST_ASSERT_EQUAL_CHAR('\0', s_environment.place[0]);
}

void test_a_tool_with_no_name_says_so_by_its_id(void)
{
    s_manifest = "[{\"id\":\"pipenv\",\"programs\":[\"orior-no-such-pipenv\"]}]";
    TEST_ASSERT_FALSE(resolved("pipenv"));
    CLI_TEST_ASSERT_CONTAINS("pipenv: not found.", s_error);
}

void test_a_tool_the_manifest_does_not_name_says_so(void)
{
    s_manifest = "[{\"id\":\"other\",\"programs\":[\"other\"]}]";
    TEST_ASSERT_FALSE(resolved("nix"));
    TEST_ASSERT_EQUAL_STRING("nix is not in the manifest", s_error);
}

void test_a_virtual_environment_takes_its_python_and_its_programs_folder(void)
{
    char python[CLI_PATH_MAX_LEN];
    venv_made(".", python);
    TEST_ASSERT_TRUE(resolved("venv"));
    TEST_ASSERT_TRUE(s_environment.has_python);
    TEST_ASSERT_EQUAL_UINT(1u, s_environment.bins);
    TEST_ASSERT_EQUAL_STRING(python, s_environment.python);
    TEST_ASSERT_EQUAL_STRING("", s_environment.place);
}

void test_a_virtual_environment_in_a_folder_records_its_place(void)
{
    char python[CLI_PATH_MAX_LEN];
    venv_made("sub/.venv", python);
    TEST_ASSERT_TRUE(resolved_at("venv", "sub/.venv"));
    TEST_ASSERT_EQUAL_STRING(python, s_environment.python);
    TEST_ASSERT_EQUAL_STRING("sub/.venv", s_environment.place);
}

void test_a_folder_with_no_python_is_no_environment(void)
{
    TEST_ASSERT_FALSE(resolved("venv"));
    CLI_TEST_ASSERT_CONTAINS(" contains no Python", s_error);
    TEST_ASSERT_FALSE(s_environment.has_python);
}

void test_a_type_of_no_environment_is_refused(void)
{
    TEST_ASSERT_FALSE(resolved("conda"));
    TEST_ASSERT_EQUAL_STRING("conda is not an environment type", s_error);
}

void test_no_cell_for_the_resolve_says_so(void)
{
    s_refused = 1u;
    TEST_ASSERT_FALSE(resolved("venv"));
    TEST_ASSERT_EQUAL_STRING("not enough memory to resolve the environment", s_error);
}

void test_pipenv_names_the_virtual_environment_of_the_folder(void)
{
    char python[CLI_PATH_MAX_LEN];
    venv_made("store/env-1", python);
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "store/env-1", .joined = folder);
    static char s_answer[CLI_PATH_MAX_LEN + 8u];
    VerbaLinea answer = {s_answer, sizeof(s_answer), 0ULL};
    mmgr_line_put(&answer, "  ");
    mmgr_line_put(&answer, folder);
    mmgr_line_put(&answer, "\r\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&answer));
    s_manifest = s_tools;
    s_program = "/usr/bin/pipenv";
    s_out = s_answer;
    TEST_ASSERT_TRUE(resolved("pipenv"));
    TEST_ASSERT_EQUAL_STRING("/usr/bin/pipenv --venv|PIPENV_IGNORE_VIRTUALENVS", s_ran);
    TEST_ASSERT_EQUAL_STRING(python, s_environment.python);
}

void test_a_tool_that_does_not_start_or_fails_says_why(void)
{
    s_manifest = s_tools;
    s_program = "/usr/bin/pipenv";
    s_starts = 0;
    TEST_ASSERT_FALSE(resolved("pipenv"));
    TEST_ASSERT_EQUAL_STRING("Pipenv: no such file", s_error);
    s_starts = 1;
    s_code = 1LL;
    s_err = "Loading...\n  No virtualenv has been created  \n\n";
    TEST_ASSERT_FALSE(resolved("pipenv"));
    TEST_ASSERT_EQUAL_STRING("Pipenv: No virtualenv has been created", s_error);
    s_err = " \n ";
    TEST_ASSERT_FALSE(resolved("pipenv"));
    TEST_ASSERT_EQUAL_STRING("Pipenv: it failed", s_error);
    s_err = "only line";
    TEST_ASSERT_FALSE(resolved("pipenv"));
    TEST_ASSERT_EQUAL_STRING("Pipenv: only line", s_error);
}

void test_no_cell_for_a_tools_answer_says_so(void)
{
    s_manifest = s_tools;
    s_program = "/usr/bin/pipenv";
    s_out = "/x";
    // the work state's cell, then the cell that the answer goes in
    s_refused = 2u;
    TEST_ASSERT_FALSE(resolved("pipenv"));
    TEST_ASSERT_EQUAL_STRING("Pipenv: cannot store its answer", s_error);
}

// `folders` written as a Nix development shell's PATH, each part between the system's separators
static const char *nix_answer(const char *const *folders, unsigned int count)
{
    static char s_answer[CLI_PATH_MAX_LEN * 24u];
    VerbaLinea line = {s_answer, sizeof(s_answer), 0ULL};
    mmgr_line_put(&line, "{\"variables\": {\"PATH\": {\"type\": \"exported\", \"value\": ");
    char joined[CLI_PATH_MAX_LEN * 22u];
    VerbaLinea list = {joined, sizeof(joined), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (at > 0u)
        {
            mmgr_line_ch(&list, g_cli_system_facts.list_separator);
        }
        mmgr_line_put(&list, folders[at]);
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&list));
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &line, .text = joined,
               .length = list.at);
    mmgr_line_put(&line, "}}}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    return s_answer;
}

void test_nix_takes_its_store_folders_and_the_first_python_among_them(void)
{
    char first[CLI_PATH_MAX_LEN];
    char second[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "nix/store/a-py/bin", .joined = first);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "nix/store/b-py/bin", .joined = second);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = first));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = second));
    cli_unity_file(first, "python3", "#!");
    cli_unity_file(second, "python3", "#!");
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = CLI_PATH_MAX_LEN});
    s_long[CLI_PATH_MAX_LEN] = '\0';
    const char *const folders[5] = {"/nix/store/none/bin", "/usr/bin", s_long, first, second};
    s_manifest = s_tools;
    s_program = "/usr/bin/nix";
    s_out = nix_answer(folders, 5u);
    TEST_ASSERT_TRUE(resolved("nix"));
    TEST_ASSERT_EQUAL_STRING("/usr/bin/nix print-dev-env --json|PIPENV_IGNORE_VIRTUALENVS", s_ran);
    TEST_ASSERT_EQUAL_UINT(3u, s_environment.bins);
    TEST_ASSERT_EQUAL_STRING("/nix/store/none/bin", s_environment.bin[0]);
    TEST_ASSERT_TRUE(s_environment.has_python);
    CLI_TEST_ASSERT_CONTAINS("a-py", s_environment.python);
}

void test_nix_keeps_at_most_its_folders_max(void)
{
    static const char *const s_folders[CLI_ENVIRONMENT_BINS + 2u] = {
        "/nix/store/0",  "/nix/store/1",  "/nix/store/2",  "/nix/store/3",  "/nix/store/4",  "/nix/store/5",
        "/nix/store/6",  "/nix/store/7",  "/nix/store/8",  "/nix/store/9",  "/nix/store/10", "/nix/store/11",
        "/nix/store/12", "/nix/store/13", "/nix/store/14", "/nix/store/15", "/nix/store/16", "/nix/store/17"};
    s_manifest = s_tools;
    s_program = "/usr/bin/nix";
    s_out = nix_answer(s_folders, CLI_ENVIRONMENT_BINS + 2u);
    TEST_ASSERT_TRUE(resolved("nix"));
    TEST_ASSERT_EQUAL_UINT(CLI_ENVIRONMENT_BINS, s_environment.bins);
    TEST_ASSERT_FALSE(s_environment.has_python);
}

void test_nix_with_no_path_or_no_json_says_so(void)
{
    s_manifest = s_tools;
    s_program = "/usr/bin/nix";
    s_out = "{\"variables\": {}}";
    TEST_ASSERT_TRUE(resolved("nix"));
    TEST_ASSERT_EQUAL_UINT(0u, s_environment.bins);
    s_out = "not json";
    TEST_ASSERT_FALSE(resolved("nix"));
    CLI_TEST_ASSERT_CONTAINS("Nix: ", s_error);
}
