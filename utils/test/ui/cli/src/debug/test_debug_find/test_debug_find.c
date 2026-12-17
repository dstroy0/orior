// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_find.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_find.c
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/programs/executables.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The toolchains that the test's manifest holds
static const char s_manifest_text[] =
    "{\"tools\": ["
    "{\"id\": \"gcc\", \"name\": \"GCC\", \"debugger\": {\"languages\": [\"c\"], \"systems\": [], \"program\": "
    "\"gdb\"}, \"builds\": {\"c.c\": [\"{program}\", \"-g\", \"{path}\", \"-o\", \"{out}\"]}},"
    "{\"id\": \"llvm\", \"name\": \"LLVM\", \"debugger\": {\"languages\": [3, \"c\", \"cpp\"], \"systems\": "
    "[\"linux\", "
    "\"macos\"], \"program\": \"lldb-dap\"}, \"builds\": {\"c\": [\"{cc}\", 7, \"{}\", \"{path}\", \"{open\"], "
    "\"cpp\": []}},"
    "{\"id\": \"other\", \"name\": \"Other\", \"debugger\": {\"languages\": [\"c\"], \"systems\": [\"windows\"], "
    "\"program\": \"x\"}},"
    "{\"id\": \"py\", \"name\": \"Python\", \"debugger\": \"none\", \"builds\": {\"py\": [\"{program}\"]}}"
    "]}";

// what the test's manifest reads: its text, which a case can give in place of the one above
static const char *s_manifest = s_manifest_text;
// the ids of the toolchains that the test's search finds, and the programs that its folders hold, each between spaces
static const char *s_found;
static const char *s_present;
// whether the test's search gives each program with no folder, and whether it fills the pool as it ends
static int s_bare;
static int s_fill_in_find;
// whether the test's tool search finds the build tool
static int s_tool_found;
// What the test's runs give: whether they ran, their exit, whether they ran past their time, and what they wrote
static int s_ran;
static long long s_code;
static int s_stopped;
static const char *s_output;
static const char *s_errors;
// whether a run fills the pool as it ends, so that the pool refuses the next cell of the call
static int s_fill_after_run;
// the words of the last run, each after a space
static char s_words[1024];
// the system's facts as the test gives them
static CliSystemFacts s_facts;

// whether `word` is among the words of `list`, each between spaces
static int listed(const char *list, const char *word)
{
    char between[CLI_NAME_MAX_LEN];
    VerbaLinea line = {between, sizeof(between), 0ULL};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    mmgr_line_ch(&line, ' ');
    (void)mmgr_line_finish(&line);
    return cellul.find(&(CatenaFinitaCfg){
               .src = list, .cap = CLI_POOL_BYTES, .other = between, .other_cap = CLI_POOL_BYTES}) != NULL;
}

// the test's manifest read into `json_out`, as the tree reads its own: its array of toolchains
static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    const unsigned long long size = CLI_UNITY_LENGTH(s_manifest);
    const unsigned int tokens_max =
        EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = s_manifest, .size = size) + 1u;
    CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens_max * sizeof(CfgJsonToken), g_cli_toolchains_owner);
    TEST_ASSERT_NOT_NULL(tokens);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = args->json_out,
                                .nodes_max = tokens_max + 1u + args->nodes_more,
                                .text_max = size + 1ULL + args->text_more, .owner = g_cli_toolchains_owner));
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg, .json = args->json_out,
                   .text = s_manifest, .size = size, .tokens = tokens, .tokens_max = tokens_max, .err_msg = &err_msg);
    g_platform_guard->buf_release(tokens, g_cli_toolchains_owner);
    return EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json_out,
                      .object = root, .name = "tools");
}

// a toolchain found in /t/<id>, with its program /t/<id>/<id>, where its id is among s_found
static void find_given(const CliToolchainsJsonCfg *args)
{
    const char *const id = cli_debug_text(
        &(CliDebugJsonNodeFallbackCtx){.json = args->json,
                                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                          .json_read = args->json, .object = args->tool, .name = "id"),
                                       .fallback = ""});
    const int found = listed(s_found, id);
    VerbaLinea folder = {args->found->folder, CLI_PATH_MAX_LEN, 0ULL};
    VerbaLinea program = {args->found->program, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&folder, found ? "/t/" : "");
    mmgr_line_put(&folder, found ? id : "");
    (void)mmgr_line_finish(&folder);
    mmgr_line_put(&program, s_bare ? "" : args->found->folder);
    mmgr_line_put(&program, (found && !s_bare) ? "/" : "");
    mmgr_line_put(&program, found ? id : "");
    (void)mmgr_line_finish(&program);
    args->found->has_program = found;
    if (s_fill_in_find)
    {
        cli_unity_pool_filled(g_cli_debug_owner);
    }
}

// the program of the first name in the folder, where s_present names it
static int program_in_given(const CliToolchainsDirCfg *args)
{
    if (!listed(s_present, args->names[0]))
    {
        return 0;
    }
    VerbaLinea path = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, args->dir);
    mmgr_line_ch(&path, '/');
    mmgr_line_put(&path, args->names[0]);
    return mmgr_line_finish(&path) != 0ULL;
}

static const char *system_given(void)
{
    return "linux";
}

// the build tool at /usr/bin/<name>, where the test finds it
static int tool_given(const CliExecutablesToolCfg *args)
{
    if (!s_tool_found)
    {
        mmgr_line_put(args->err_msg, "no tool");
        return 0;
    }
    VerbaLinea path = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, "/usr/bin/");
    mmgr_line_put(&path, args->name);
    return mmgr_line_finish(&path) != 0ULL;
}

// a text put in a cell of the runs' owner, as a run puts what it wrote
static char *ran_text(const char *text, unsigned long long *size)
{
    *size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->temporary_buf_alloc(*size + 1ULL, g_cli_runs_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = *size + 1ULL});
    return cell;
}

// a run as the test gives it, its words kept
static int run_given(const CliWordsCtx *args)
{
    VerbaLinea words = {s_words, sizeof(s_words), 0ULL};
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        mmgr_line_ch(&words, ' ');
        mmgr_line_put(&words, args->words[at]);
    }
    (void)mmgr_line_finish(&words);
    if (!s_ran)
    {
        mmgr_line_put(args->err_msg, "cannot start");
        return 0;
    }
    args->run_result->code = s_code;
    args->run_result->stopped = s_stopped;
    args->run_result->out = ran_text(s_output, &args->run_result->out_size);
    args->run_result->err = ran_text(s_errors, &args->run_result->err_size);
    if (s_fill_after_run)
    {
        cli_unity_pool_filled(g_cli_debug_owner);
    }
    return 1;
}

// the system's facts of the tree, read before the test's take their name
static const CliSystemFacts *facts_of_the_tree(void)
{
    return &g_cli_system_facts;
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};
static const CliToolchainsJsonNs s_test_find = {.find = find_given};
static const CliToolchainsDirNs s_test_dir = {.program_in = program_in_given};
static const CliExecutablesToolNs s_test_tool = {.program = tool_given};
static const CliWordsNs s_test_words = {.run_result_free = cli_run_result_free,
                                        .run = run_given,
                                        .run_result_feed = cli_run_result_feed,
                                        .run_result_within = run_given};

// the source compiled here, with the test's manifest, search, system, tool, runs and facts
#define cli_toolchains_json_nodes_more s_test_manifest
#define cli_toolchains_json s_test_find
#define cli_toolchains_dir s_test_dir
#define cli_toolchains_system system_given
#define cli_executables_tool s_test_tool
#define cli_words_internal s_test_words
#define g_cli_system_facts s_facts
#include "ui/cli/src/debug/debug_find.c"
#undef cli_toolchains_json_nodes_more
#undef cli_toolchains_json
#undef cli_toolchains_dir
#undef cli_toolchains_system
#undef cli_executables_tool
#undef cli_words_internal
#undef g_cli_system_facts

// the spec that a search copies, and what a call says of why it failed
static CliJson s_spec;
static char s_why[2048];
static VerbaLinea s_err = {s_why, sizeof(s_why), 0ULL};
// the folder of a case's files
static char s_dir[CLI_PATH_MAX_LEN];

// the adapter of `language` searched, with `ahead` first: whether the call found one
static int adapter_found(const char *language, const char *ahead, char *tool, char *tool_id, char *program,
                         unsigned int *spec)
{
    const int found = cli_debug_adapter(&(CliDebugErrMsgCtx){.err_msg = &s_err,
                                                             .language = language,
                                                             .ahead = ahead,
                                                             .json_out = &s_spec,
                                                             .spec = spec,
                                                             .tool = tool,
                                                             .tool_id = tool_id,
                                                             .program = program});
    (void)mmgr_line_finish(&s_err);
    return found;
}

// the program of `path` in `language` built in the case's folder: whether the call built it, its program into
// `program`
static int built(const char *language, const char *path, char *program, int *made)
{
    const int done = cli_debug_build(&(CliDebugErrMsgLanguageCtx){.err_msg = &s_err,
                                                                  .language = language,
                                                                  .ahead = "",
                                                                  .program = program,
                                                                  .root = s_dir,
                                                                  .path = path,
                                                                  .built = made});
    (void)mmgr_line_finish(&s_err);
    return done;
}

// the program of a CMake or Meson build: whether the call built it
static int program_built(const char *tool, char *program)
{
    CliProgram made = {0};
    memor.cpy(&(MemoriaCfg){.dst = made.tool, .src = tool, .bytes = CLI_UNITY_LENGTH(tool) + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = made.build, .src = "/b", .bytes = 3u});
    memor.cpy(&(MemoriaCfg){.dst = made.target, .src = "app", .bytes = 4u});
    memor.cpy(&(MemoriaCfg){.dst = made.config, .src = "Debug", .bytes = 6u});
    memor.cpy(&(MemoriaCfg){.dst = made.program, .src = "/b/app", .bytes = 7u});
    const int done =
        cli_debug_build_program(&(CliDebugErrMsgProgramCtx){.err_msg = &s_err, .program = program, .made = &made});
    (void)mmgr_line_finish(&s_err);
    return done;
}

void setUp(void)
{
    cli_unity_begun();
    s_manifest = s_manifest_text;
    s_found = "";
    s_present = "";
    s_tool_found = 1;
    s_ran = 1;
    s_code = 0LL;
    s_stopped = 0;
    s_output = "";
    s_errors = "";
    s_fill_after_run = 0;
    s_bare = 0;
    s_fill_in_find = 0;
    s_words[0] = '\0';
    s_facts = *facts_of_the_tree();
    s_facts.program_end = "";
    s_err.at = 0ULL;
    s_why[0] = '\0';
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = &s_spec,
                                .nodes_max = 64u, .text_max = 1024ULL, .owner = g_cli_debug_owner));
    cli_unity_folder("debug_find", s_dir);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
    g_platform_guard->buf_release(s_spec.node, g_cli_debug_owner);
}

void test_a_language_that_no_toolchain_debugs_names_no_debugger(void)
{
    char tool[CLI_NAME_MAX_LEN];
    char tool_id[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    unsigned int spec = 0u;
    TEST_ASSERT_FALSE(adapter_found("rust", "", tool, tool_id, program, &spec));
    CLI_TEST_ASSERT_CONTAINS("rust", s_why);
}

void test_a_language_whose_debuggers_are_not_found_names_each_toolchain(void)
{
    char tool[CLI_NAME_MAX_LEN];
    char tool_id[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    unsigned int spec = 0u;
    s_found = " gcc ";
    TEST_ASSERT_FALSE(adapter_found("c", "", tool, tool_id, program, &spec));
    CLI_TEST_ASSERT_CONTAINS("GCC", s_why);
    CLI_TEST_ASSERT_CONTAINS(cli_message("list.or"), s_why);
    CLI_TEST_ASSERT_CONTAINS("LLVM", s_why);
    CLI_TEST_ASSERT_NOT_CONTAINS("Other", s_why);
    CLI_TEST_ASSERT_NOT_CONTAINS("Python", s_why);
}

void test_the_first_toolchain_whose_folder_holds_its_debugger_gives_the_adapter(void)
{
    char tool[CLI_NAME_MAX_LEN];
    char tool_id[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    unsigned int spec = 0u;
    s_found = " gcc llvm ";
    s_present = " gdb lldb-dap ";
    TEST_ASSERT_TRUE(adapter_found("c", "", tool, tool_id, program, &spec));
    TEST_ASSERT_EQUAL_STRING("GCC", tool);
    TEST_ASSERT_EQUAL_STRING("gcc", tool_id);
    TEST_ASSERT_EQUAL_STRING("/t/gcc/gdb", program);
    TEST_ASSERT_EQUAL_STRING("gdb", cli_debug_text(&(CliDebugJsonNodeFallbackCtx){
                                        .json = &s_spec,
                                        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                           .json_read = &s_spec, .object = spec, .name = "program"),
                                        .fallback = ""}));
}

void test_a_toolchain_whose_name_or_id_passes_its_place_gives_way_to_the_next(void)
{
    // a toolchain whose name fills CLI_NAME_MAX_LEN, one whose id does, and GCC, each found with its debugger
    static char s_wide[CLI_NAME_MAX_LEN + 1u];
    static char s_text[CLI_NAME_MAX_LEN * 4u];
    static char s_ids[CLI_NAME_MAX_LEN * 2u];
    memor.set(&(MemoriaCfg){.dst = s_wide, .val = 'w', .bytes = CLI_NAME_MAX_LEN});
    static const char s_debugger[] = "\"debugger\": {\"languages\": [\"c\"], \"systems\": [], \"program\": \"gdb\"}}";
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&text, "{\"tools\": [{\"id\": \"long\", \"name\": \"");
    mmgr_line_put(&text, s_wide);
    mmgr_line_put(&text, "\", ");
    mmgr_line_put(&text, s_debugger);
    mmgr_line_put(&text, ", {\"id\": \"");
    mmgr_line_put(&text, s_wide);
    mmgr_line_put(&text, "\", \"name\": \"Wide\", ");
    mmgr_line_put(&text, s_debugger);
    mmgr_line_put(&text, ", {\"id\": \"gcc\", \"name\": \"GCC\", ");
    mmgr_line_put(&text, s_debugger);
    mmgr_line_put(&text, "]}");
    (void)mmgr_line_finish(&text);
    VerbaLinea ids = {s_ids, sizeof(s_ids), 0ULL};
    mmgr_line_put(&ids, " long ");
    mmgr_line_put(&ids, s_wide);
    mmgr_line_put(&ids, " gcc ");
    (void)mmgr_line_finish(&ids);
    s_manifest = s_text;
    s_found = s_ids;
    s_present = " gdb ";
    char tool[CLI_NAME_MAX_LEN];
    char tool_id[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    unsigned int spec = 0u;
    TEST_ASSERT_TRUE_MESSAGE(adapter_found("c", "", tool, tool_id, program, &spec), s_why);
    TEST_ASSERT_EQUAL_STRING("GCC", tool);
    TEST_ASSERT_EQUAL_STRING("gcc", tool_id);
    // a name one byte shorter fits
    s_wide[CLI_NAME_MAX_LEN - 1u] = '\0';
    text.at = 0ULL;
    mmgr_line_put(&text, "{\"tools\": [{\"id\": \"long\", \"name\": \"");
    mmgr_line_put(&text, s_wide);
    mmgr_line_put(&text, "\", ");
    mmgr_line_put(&text, s_debugger);
    mmgr_line_put(&text, "]}");
    (void)mmgr_line_finish(&text);
    s_found = " long ";
    TEST_ASSERT_TRUE_MESSAGE(adapter_found("c", "", tool, tool_id, program, &spec), s_why);
    TEST_ASSERT_EQUAL_STRING(s_wide, tool);
    TEST_ASSERT_EQUAL_STRING("long", tool_id);
}

void test_the_toolchain_named_ahead_is_searched_first(void)
{
    char tool[CLI_NAME_MAX_LEN];
    char tool_id[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    unsigned int spec = 0u;
    s_found = " gcc llvm ";
    s_present = " gdb lldb-dap ";
    TEST_ASSERT_TRUE(adapter_found("c", "llvm", tool, tool_id, program, &spec));
    TEST_ASSERT_EQUAL_STRING("llvm", tool_id);
    TEST_ASSERT_EQUAL_STRING("/t/llvm/lldb-dap", program);
}

void test_a_toolchain_found_without_its_debugger_gives_way_to_the_next(void)
{
    char tool[CLI_NAME_MAX_LEN];
    char tool_id[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    unsigned int spec = 0u;
    s_found = " gcc llvm ";
    s_present = " lldb-dap ";
    TEST_ASSERT_TRUE(adapter_found("c", "", tool, tool_id, program, &spec));
    TEST_ASSERT_EQUAL_STRING("LLVM", tool);
}

void test_a_build_tool_that_is_not_found_builds_nothing(void)
{
    char program[CLI_PATH_MAX_LEN];
    s_tool_found = 0;
    TEST_ASSERT_FALSE(program_built("cmake", program));
    CLI_TEST_ASSERT_CONTAINS("no tool", s_why);
}

void test_a_cmake_program_builds_its_target_in_its_configuration(void)
{
    char program[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(program_built("cmake", program));
    TEST_ASSERT_EQUAL_STRING(" /usr/bin/cmake --build /b --target app --config Debug", s_words);
    TEST_ASSERT_EQUAL_STRING("/b/app", program);
}

void test_a_meson_program_compiles_its_target(void)
{
    char program[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(program_built("meson", program));
    TEST_ASSERT_EQUAL_STRING(" /usr/bin/meson compile -C /b app", s_words);
}

void test_a_build_tool_that_cannot_start_says_why(void)
{
    char program[CLI_PATH_MAX_LEN];
    s_ran = 0;
    TEST_ASSERT_FALSE(program_built("cmake", program));
    TEST_ASSERT_EQUAL_STRING("/usr/bin/cmake: cannot start", s_why);
}

void test_a_failed_build_reports_the_last_lines_that_are_not_blank(void)
{
    char program[CLI_PATH_MAX_LEN];
    s_code = 2LL;
    s_output = "one\r\ntwo\n  \n\t\n\nthree\nfour\nfive\nsix\nseven\neight\n";
    s_errors = "nine\nten\neleven\ntwelve\nthirteen\n";
    TEST_ASSERT_FALSE(program_built("cmake", program));
    CLI_TEST_ASSERT_CONTAINS("app", s_why);
    CLI_TEST_ASSERT_CONTAINS(":\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\neleven\ntwelve\nthirteen",
                             s_why);
    CLI_TEST_ASSERT_NOT_CONTAINS("one", s_why);
}

void test_a_failed_build_whose_output_the_pool_cannot_hold_reports_its_target(void)
{
    char program[CLI_PATH_MAX_LEN];
    s_code = 1LL;
    s_output = "oops";
    s_fill_after_run = 1;
    TEST_ASSERT_FALSE(program_built("cmake", program));
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_CONTAINS("app", s_why);
    CLI_TEST_ASSERT_NOT_CONTAINS("oops", s_why);
}

void test_a_language_with_no_build_of_its_own_needs_none(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    TEST_ASSERT_TRUE(built("rust", "main.rs", program, &made));
    TEST_ASSERT_FALSE(made);
}

void test_a_build_whose_compiler_is_not_found_names_each_toolchain(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    TEST_ASSERT_FALSE(built("c", "main.c", program, &made));
    CLI_TEST_ASSERT_CONTAINS("GCC", s_why);
    CLI_TEST_ASSERT_CONTAINS("LLVM", s_why);
}

void test_a_build_by_the_files_extension_runs_its_words_into_build_debug(void)
{
    char program[CLI_PATH_MAX_LEN];
    char required[CLI_PATH_MAX_LEN];
    int made = 0;
    s_found = " gcc ";
    TEST_ASSERT_TRUE(built("c", "src/main.c", program, &made));
    TEST_ASSERT_TRUE(made);
    VerbaLinea line = {required, sizeof(required), 0ULL};
    mmgr_line_put(&line, " /t/gcc/gcc -g src/main.c -o ");
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "/build/debug/main");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(required, s_words);
    CLI_TEST_ASSERT_CONTAINS("/build/debug/main", program);
}

void test_a_program_takes_the_ending_of_the_system_in_place_of_its_own(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 0;
    s_found = " gcc ";
    s_facts.program_end = ".exe";
    TEST_ASSERT_TRUE(built("c", "tool.v2.c", program, &made));
    CLI_TEST_ASSERT_CONTAINS("/build/debug/tool.exe", program);
    TEST_ASSERT_TRUE(built("c", "tool.c", program, &made));
    CLI_TEST_ASSERT_CONTAINS("/build/debug/tool.exe", program);
}

void test_a_build_of_the_language_alone_finds_its_programs_in_the_compilers_folder(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 0;
    s_found = " llvm ";
    s_present = " cc  ";
    TEST_ASSERT_TRUE(built("c", "main.h", program, &made));
    TEST_ASSERT_EQUAL_STRING(" /t/llvm/cc  /t/llvm/ main.h {open", s_words);
}

void test_a_file_with_no_extension_or_a_leading_dot_builds_by_its_language_alone(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 0;
    s_found = " llvm ";
    s_present = " cc  ";
    TEST_ASSERT_TRUE(built("c", "src/Makefile", program, &made));
    CLI_TEST_ASSERT_CONTAINS("/build/debug/Makefile", program);
    TEST_ASSERT_TRUE(built("c", ".hidden", program, &made));
    CLI_TEST_ASSERT_CONTAINS("/build/debug/.hidden", program);
}

void test_a_name_that_starts_with_its_dot_keeps_it_before_the_ending_of_the_system(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 0;
    s_found = " gcc ";
    s_facts.program_end = ".exe";
    TEST_ASSERT_TRUE(built("c", ".hidden.c", program, &made));
    CLI_TEST_ASSERT_CONTAINS("/build/debug/.hidden.exe", program);
}

void test_a_compiler_with_no_folder_finds_its_programs_in_none(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 0;
    s_found = " llvm ";
    s_present = " cc  ";
    s_bare = 1;
    TEST_ASSERT_TRUE(built("c", "main.h", program, &made));
    TEST_ASSERT_EQUAL_STRING(" /cc  / main.h {open", s_words);
}

void test_a_build_whose_words_the_pool_cannot_hold_says_so(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " gcc ";
    s_fill_in_find = 1;
    TEST_ASSERT_FALSE(built("c", "main.c", program, &made));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(cli_message("debug-find.cell-words-build-read"), s_why);
}

void test_a_build_word_whose_program_is_not_in_the_compilers_folder_names_it(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " llvm ";
    TEST_ASSERT_FALSE(built("c", "main.h", program, &made));
    TEST_ASSERT_FALSE(made);
    CLI_TEST_ASSERT_CONTAINS("LLVM", s_why);
    CLI_TEST_ASSERT_CONTAINS("cc", s_why);
}

void test_a_build_of_no_words_says_it_has_no_program(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " llvm ";
    TEST_ASSERT_FALSE(built("cpp", "main.cpp", program, &made));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug-find.build-no-program"), s_why);
}

void test_a_build_in_a_tree_whose_build_folder_cannot_be_made_says_so(void)
{
    char program[CLI_PATH_MAX_LEN];
    char root[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " gcc ";
    cli_unity_file(s_dir, "file", "x");
    VerbaLinea line = {root, sizeof(root), 0ULL};
    mmgr_line_put(&line, s_dir);
    mmgr_line_put(&line, "/file");
    (void)mmgr_line_finish(&line);
    const int done = cli_debug_build(&(CliDebugErrMsgLanguageCtx){.err_msg = &s_err,
                                                                  .language = "c",
                                                                  .ahead = "",
                                                                  .program = program,
                                                                  .root = root,
                                                                  .path = "main.c",
                                                                  .built = &made});
    (void)mmgr_line_finish(&s_err);
    TEST_ASSERT_FALSE(done);
    TEST_ASSERT_EQUAL_STRING(cli_message("debug-find.build-debug-cannot-make"), s_why);
}

void test_a_build_that_cannot_start_says_why(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " gcc ";
    s_ran = 0;
    TEST_ASSERT_FALSE(built("c", "main.c", program, &made));
    TEST_ASSERT_EQUAL_STRING("/t/gcc/gcc: cannot start", s_why);
}

void test_a_build_that_ran_past_its_time_says_so(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " gcc ";
    s_stopped = 1;
    TEST_ASSERT_FALSE(built("c", "main.c", program, &made));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug-find.build-took-longer-than"), s_why);
}

void test_a_failed_build_reports_its_errors_then_its_output_trimmed(void)
{
    char program[CLI_PATH_MAX_LEN];
    char required[1024];
    int made = 1;
    s_found = " gcc ";
    s_code = 1LL;
    s_errors = " \n\terror: x\n";
    s_output = "note: y \r\n";
    TEST_ASSERT_FALSE(built("c", "main.c", program, &made));
    VerbaLinea line = {required, sizeof(required), 0ULL};
    mmgr_line_put(&line, cli_message("debug-find.build-debugging-failed"));
    mmgr_line_put(&line, "error: x\nnote: y");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(required, s_why);
}

void test_a_failed_build_that_wrote_nothing_reports_no_text(void)
{
    char program[CLI_PATH_MAX_LEN];
    int made = 1;
    s_found = " gcc ";
    s_code = 1LL;
    TEST_ASSERT_FALSE(built("c", "main.c", program, &made));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug-find.build-debugging-failed"), s_why);
}
