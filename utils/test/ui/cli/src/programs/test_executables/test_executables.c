// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/executables/executables.c
//
// A manifest of the case names the toolchains. Stand-ins take the PATH and the program found on it, and the run of a
// program. They also take the lines of a job's run, a job's values, and the artifacts of CMake and Meson. The names
// of the build scripts, the files of a folder of the case and the JSON stay the tree's own
#include "includes/messages/messages.h"
#include "includes/executables/executables.h"
#include "includes/executables/executables_internal.h"
#include "includes/json_tree/json_tree.h"
#include "includes/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls of the parts, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// the manifest of the case: rust with its name, and a tool with none
#define TEST_MANIFEST "[{\"id\":\"rust\",\"name\":\"Rust\"},{\"id\":\"bare\"}]"

static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = args->json_out,
                      .text = TEST_MANIFEST, .size = sizeof(TEST_MANIFEST) - 1u, .err_msg = &err_msg,
                      .owner = g_cli_executables_owner);
}

// whether the search finds the tool's program, its path, and whether the program asked for lies beside it
static int s_has_program;
static const char *s_found_program;
static int s_program_beside;

static char (*path_allocated_given(unsigned int *count, const CellOwner *owner)) [CLI_PATH_MAX_LEN] {
    (void)owner;
    *count = 0u;
    return NULL;
}

static void find_given(const CliToolchainsJsonCfg *args)
{
    args->found->has_program = s_has_program;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->program, .src = s_found_program, .cap = 64u});
}

static int program_in_given(const CliToolchainsDirCfg *args)
{
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->dir);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->names[0]);
    (void)mmgr_line_finish(&line);
    return s_program_beside;
}

// Whether a program starts, the code that it ends with, and what it writes on its output and its errors. The words of
// its last run, joined by spaces
static int s_starts;
static long long s_code;
static const char *s_out;
static const char *s_err;
static char s_words_seen[2048];

// `text` in a cell of the runs, as a run's output holds it
static char *run_text(const char *text, unsigned long long *size)
{
    *size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->temporary_buf_alloc(*size + 1ULL, g_cli_runs_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = *size + 1ULL});
    return cell;
}

static int run_given(const CliWordsCtx *args)
{
    VerbaLinea line = {s_words_seen, sizeof(s_words_seen), 0ULL};
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "  no such program\n");
        return 0;
    }
    args->run_result->out = run_text(s_out, &args->run_result->out_size);
    args->run_result->err = run_text(s_err, &args->run_result->err_size);
    args->run_result->code = s_code;
    return 1;
}

// the lines that a job's run printed, NULL after the last
static const char *const *s_lines;

static unsigned int lines_count_given(const CliRunnerLinesIndexCfg *args)
{
    (void)args;
    unsigned int count = 0u;
    while ((s_lines != NULL) && (s_lines[count] != NULL))
    {
        count += 1u;
    }
    return count;
}

static unsigned long long lines_longest_given(const CliRunnerLinesIndexCfg *args)
{
    unsigned long long longest = 0ULL;
    for (unsigned int at = 0u; at < lines_count_given(args); at += 1u)
    {
        const unsigned long long length = CLI_UNITY_LENGTH(s_lines[at]);
        longest = (length > longest) ? length : longest;
    }
    return longest;
}

static unsigned long long lines_read_given(const CliRunnerLinesIndexCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = s_lines[args->index], .cap = args->capacity});
    return CLI_UNITY_LENGTH(s_lines[args->index]);
}

// the values of a job, each a key and its value, NULL after the last key
static const char *const *s_values;

static const char *first_given(const CliExecutablesKeyCtx *args)
{
    for (unsigned int at = 0u; (s_values != NULL) && (s_values[at] != NULL); at += 2u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_values[at], .other = args->key, .cap = 64u}))
        {
            return s_values[at + 1u];
        }
    }
    return args->fallback;
}

static void build_folder_given(const CliExecutablesOutCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = "build/", .cap = CLI_PATH_MAX_LEN});
}

// whether the call finds CMake's or Meson's artifact, which it writes as the build folder and the name
static int s_artifact_found;

static int artifact_given(const CliExecutablesNameOutCtx *args)
{
    called((args->config != NULL) ? args->config : "meson");
    VerbaLinea line = {args->out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->build);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return s_artifact_found;
}

// whether a PyInstaller spec names its program, and the folder that it builds into
static int s_spec_named;

static int spec_init_given(const CliExecutablesTextExeCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "dist/app", .cap = CLI_PATH_MAX_LEN});
    return s_spec_named;
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};
static const CliToolchainsJsonNs s_test_find = {.find = find_given};
static const CliToolchainsDirNs s_test_program_in = {.program_in = program_in_given};
static const CliWordsNs s_test_words = {.run_result_free = cli_run_result_free, .run = run_given};
static const CliRunnerLinesIndexNs s_test_lines = {
    .lines_count = lines_count_given, .lines_longest = lines_longest_given, .lines_read = lines_read_given};
static const CliExecutablesKeyNs s_test_first = {.first = first_given};
static const CliExecutablesOutNs s_test_build_folder = {.build_folder = build_folder_given};
static const CliExecutablesNameOutNs s_test_artifacts = {.cmake_artifact = artifact_given,
                                                         .meson_artifact = artifact_given};
static const CliExecutablesTextExeNs s_test_spec = {.spec_init = spec_init_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;

static void *temporary_refused(size_t size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

// whether the stand-in of the lines' index reads the tree's own index, for the cases of the first suite
static int s_tree_own;

// the source compiled here, with the test's manifest, PATH, runs, lines, values, artifacts, spec and guard
#define g_platform_guard s_test_guard
#define cli_toolchains_json_nodes_more s_test_manifest
#define cli_toolchains_path_allocated path_allocated_given
#define cli_toolchains_json s_test_find
#define cli_toolchains_dir s_test_program_in
#define cli_words_internal s_test_words
#define cli_runner_lines_index (*(s_tree_own ? &cli_runner_lines_index : &s_test_lines))
#define cli_executables_key_internal s_test_first
#define cli_executables_out_internal s_test_build_folder
#define cli_executables_name_out_internal s_test_artifacts
#define cli_executables_text_exe_internal s_test_spec
#include "includes/executables/executables.c"
#undef g_platform_guard
#undef cli_toolchains_json_nodes_more
#undef cli_toolchains_path_allocated
#undef cli_toolchains_json
#undef cli_toolchains_dir
#undef cli_words_internal
#undef cli_runner_lines_index
#undef cli_executables_key_internal
#undef cli_executables_out_internal
#undef cli_executables_name_out_internal
#undef cli_executables_text_exe_internal

// the folder of the case, and why a call failed
static char s_root[CLI_PATH_MAX_LEN];
static char s_why[CLI_ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg = {s_why, sizeof(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_why;
}

// whether the reason holds `text`
static int why_holds(const char *text)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = why_read(), .cap = sizeof(s_why), .other = text, .other_cap = CLI_UNITY_LENGTH(text) + 1u}) !=
           NULL;
}

// ---- the fixture of the first suite of executables.c ----

static const char s_dotnet_project[] = "app/Hello.csproj";
// the lines' rings over bytes of the suite's own, as the runner positions its rings over its span of the rings block
static CliRunLines s_run_lines;
static embed_u8 s_run_lines_text[CLI_LINES_TEXT];
static CliRunnerLine s_run_lines_records[CLI_LINES_MAX];

// `path` joined under `folder`, in a static text, with the program's file name for this platform
static const char *program_in(const char *folder, const char *program)
{
    static char s_requested[CLI_PATH_MAX_LEN];
    char file[CLI_NAME_MAX_LEN];
    VerbaLinea line = {s_requested, sizeof(s_requested), 0ULL};
    EMBED_CALL(cli_executables_name_out_folder_internal.program_file, CliExecutablesNameOutFolderCtx, .name = program,
               .out = file);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, file);
    (void)mmgr_line_finish(&line);
    return s_requested;
}

void setUp(void)
{
    cli_unity_begun();
    s_tree_own = 0;
    s_run_lines.text_bytes = s_run_lines_text;
    s_run_lines.line_bytes = s_run_lines_records;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_calls[0] = '\0';
    s_has_program = 1;
    s_found_program = "/opt/rust/bin/rustc";
    s_program_beside = 1;
    s_starts = 1;
    s_code = 0LL;
    s_out = "";
    s_err = "";
    s_words_seen[0] = '\0';
    s_lines = NULL;
    s_values = NULL;
    s_artifact_found = 1;
    s_spec_named = 1;
    cli_unity_folder("executables", s_root);
    s_err_msg.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- a toolchain's program ----

// the program `name` of `tool` into `path`: what the call answers
static int program_of(const char *tool, const char *name, char *path)
{
    s_err_msg.at = 0ULL;
    return cli_executables_program(
        &(CliExecutablesToolCfg){.tool = tool, .name = name, .path = path, .err_msg = &s_err_msg});
}

void test_a_program_lies_beside_its_toolchain_s_tool(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(program_of("rust", "cargo", path));
    TEST_ASSERT_EQUAL_STRING("/opt/rust/bin/cargo", path);
}

void test_a_program_of_no_toolchain_or_not_found_says_which(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(program_of("none", "cargo", path));
    TEST_ASSERT_TRUE(why_holds("none"));
    s_has_program = 0;
    TEST_ASSERT_FALSE(program_of("rust", "cargo", path));
    TEST_ASSERT_TRUE(why_holds("Rust"));
    s_has_program = 1;
    s_program_beside = 0;
    TEST_ASSERT_FALSE(program_of("bare", "x", path));
    TEST_ASSERT_TRUE(why_holds("bare"));
    // a tool found with no folder in its path has no folder to look beside
    s_program_beside = 1;
    s_found_program = "rustc";
    TEST_ASSERT_FALSE(program_of("rust", "cargo", path));
}

// ---- a program's version ----

// the version that `out` reports: what the read answers, the numbers into the three
static unsigned long long s_major;
static unsigned long long s_minor;
static unsigned long long s_patch;

static int version_of(const char *out, int patch)
{
    s_out = out;
    s_err_msg.at = 0ULL;
    return cli_executables_version_read(&(CliExecutablesVersionCfg){.program = "node",
                                                                    .major = &s_major,
                                                                    .minor = &s_minor,
                                                                    .patch = patch ? &s_patch : NULL,
                                                                    .err_msg = &s_err_msg});
}

void test_a_version_is_read_with_or_without_its_v(void)
{
    TEST_ASSERT_TRUE(version_of("  v24.17.3\n", 1));
    TEST_ASSERT_EQUAL_UINT64(24ULL, s_major);
    TEST_ASSERT_EQUAL_UINT64(17ULL, s_minor);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_patch);
    TEST_ASSERT_EQUAL_STRING("node --version", s_words_seen);
    // the read passes over the parts that are no numbers, and a call may want no patch
    TEST_ASSERT_TRUE(version_of("go1a..2.3.4", 0));
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_major);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_minor);
}

void test_a_version_of_fewer_than_three_numbers_or_no_run_says_so(void)
{
    TEST_ASSERT_FALSE(version_of(" 1.2 \n", 1));
    TEST_ASSERT_TRUE(why_holds("1.2"));
    s_starts = 0;
    TEST_ASSERT_FALSE(version_of("", 1));
    TEST_ASSERT_EQUAL_STRING("node:   no such program\n", why_read());
}

// ---- a tool's output ----

// the output of `rust`'s cargo with `count` words of `request`: what the call answers
static int output_of(const char *const *request, unsigned int count)
{
    static CliRunResult *result;
    result = cli_run_result_alloc();
    s_err_msg.at = 0ULL;
    const int read = cli_executables_output(&(CliExecutablesNameCtx){.name = "cargo",
                                                                     .folder = s_root,
                                                                     .tool = "rust",
                                                                     .request = request,
                                                                     .count = count,
                                                                     .run_result = result,
                                                                     .err_msg = &s_err_msg});
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = result);
    return read;
}

void test_a_tool_s_output_comes_from_its_program_with_the_words_asked(void)
{
    TEST_ASSERT_TRUE(output_of((const char *const[]){"build", "--release"}, 2u));
    TEST_ASSERT_EQUAL_STRING("/opt/rust/bin/cargo build --release", s_words_seen);
    static const char *words[16];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        words[at] = "w";
    }
    TEST_ASSERT_TRUE(output_of(words, 16u));
    TEST_ASSERT_EQUAL_STRING("/opt/rust/bin/cargo w w w w w w w w w w w w w w", s_words_seen);
}

void test_a_tool_that_fails_or_is_not_found_says_why_in_one_trimmed_line(void)
{
    s_code = 101LL;
    s_err = "\n  error: no Cargo.toml  \n";
    TEST_ASSERT_FALSE(output_of((const char *const[]){"build"}, 1u));
    TEST_ASSERT_EQUAL_STRING("cargo build: error: no Cargo.toml", why_read());
    s_starts = 0;
    TEST_ASSERT_FALSE(output_of(NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("cargo : no such program", why_read());
    s_has_program = 0;
    TEST_ASSERT_FALSE(output_of(NULL, 0u));
}

// ---- the artifact of a job ----

// the artifact of the job `id` with the lines and values of the case, into `path`: what the call answers
static int artifact_of(const char *id, char *path)
{
    s_err_msg.at = 0ULL;
    return cli_executables_init(&(CliExecutablesPathCfg){
        .path = path, .err_msg = &s_err_msg, .values = NULL, .root = s_root, .id = id, .lines = NULL});
}

// the path `rest` under the folder of the case, made a file where `made` is 1
static const char *under_root(const char *rest, int made)
{
    static char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, rest);
    (void)mmgr_line_finish(&line);
    if (made)
    {
        char folder[CLI_PATH_MAX_LEN];
        TEST_ASSERT_TRUE(
            EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder));
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = "x", .size = 1u));
    }
    return path;
}

// `rest` with the end of a program's file on this system after it, as cli_program_file names the file
static const char *program_named(const char *rest)
{
    static char named[CLI_PATH_MAX_LEN];
    VerbaLinea line = {named, sizeof(named), 0ULL};
    mmgr_line_put(&line, rest);
    mmgr_line_put(&line, g_cli_system_facts.program_end);
    (void)mmgr_line_finish(&line);
    return named;
}

void test_an_id_that_names_no_executable_job_or_build_script_says_so(void)
{
    char path[CLI_PATH_MAX_LEN];
    static const char *const ids[4] = {"job/Cargo.toml:app", "executable/Cargo.toml", "executable/:app",
                                       "executable/readme.md:app"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_FALSE_MESSAGE(artifact_of(ids[at], path), ids[at]);
        TEST_ASSERT_NOT_EQUAL(0, why_read()[0]);
    }
    // a colon before the script's place
    TEST_ASSERT_FALSE(artifact_of("execut:able/x", path));
    // a tree with an empty name, whose script of no name joins to a path with no parent
    s_err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(cli_executables_init(&(CliExecutablesPathCfg){
        .path = path, .err_msg = &s_err_msg, .values = NULL, .root = "", .id = "executable/:app", .lines = NULL}));
    static char expected[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "executables.not-build-script",
                                     .out = &line,
                                     .names = (const char *const[]){"script"},
                                     .values = (const char *const[]){""},
                                     .count = 1u});
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, why_read());
}

void test_cargo_s_artifact_lies_in_its_target_folder_by_profile_and_target(void)
{
    char path[CLI_PATH_MAX_LEN];
    cli_unity_file(s_root, "Cargo.toml", "[package]\n");
    static char target[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {target, sizeof(target), 0ULL};
    mmgr_line_put(&line, "{\"target_directory\":\"");
    // the folder escaped as a JSON string holds it, as a folder of Windows holds backslashes
    // Explicit cast reads the folder's text as its bytes
    cli_json_escaped_lossy(&(CliJsonTreeLengthOutCfg){
        .length = CLI_UNITY_LENGTH(s_root), .out = &line, .text_bytes = (const unsigned char *)s_root});
    mmgr_line_put(&line, "/target\"}");
    (void)mmgr_line_finish(&line);
    s_out = target;
    (void)under_root(program_named("target/debug/app"), 1);
    TEST_ASSERT_TRUE(artifact_of("executable/Cargo.toml:app", path));
    TEST_ASSERT_EQUAL_STRING(under_root(program_named("target/debug/app"), 0), path);
    static const char *const release[4] = {"profile", "release", "target", "x86_64-pc-windows-gnu"};
    s_values = release;
    (void)under_root("target/x86_64-pc-windows-gnu/release/app.exe", 1);
    TEST_ASSERT_TRUE(artifact_of("executable/Cargo.toml:app", path));
    static const char *const linux_target[4] = {"profile", "dev", "target", "aarch64-unknown-linux-gnu"};
    s_values = linux_target;
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
    TEST_ASSERT_TRUE(why_holds("aarch64-unknown-linux-gnu/debug/app"));
}

void test_cargo_s_metadata_that_fails_or_names_no_target_says_why(void)
{
    char path[CLI_PATH_MAX_LEN];
    cli_unity_file(s_root, "Cargo.toml", "[package]\n");
    s_out = "{}";
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
    TEST_ASSERT_TRUE(why_holds(cli_message("executables.cargo-metadata-no-target")));
    s_out = "not json";
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
    TEST_ASSERT_TRUE(why_holds(cli_message("executables.cargo-metadata")));
    s_code = 1LL;
    s_err = " the manifest breaks \n";
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
    TEST_ASSERT_TRUE(why_holds("the manifest breaks"));
    s_starts = 0;
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
    s_program_beside = 0;
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
}

void test_cargo_s_target_folder_past_the_room_of_a_path_says_why(void)
{
    char path[CLI_PATH_MAX_LEN];
    cli_unity_file(s_root, "Cargo.toml", "[package]\n");
    static char target[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {target, sizeof(target), 0ULL};
    mmgr_line_put(&line, "{\"target_directory\":\"/");
    for (unsigned int at = 1u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 't');
    }
    mmgr_line_put(&line, "\"}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    s_out = target;
    TEST_ASSERT_FALSE(artifact_of("executable/Cargo.toml:app", path));
    TEST_ASSERT_TRUE(why_holds(cli_message("executables.cargo-target-too-long")));
}

void test_cmake_and_meson_artifacts_come_from_their_build_folders(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(artifact_of("executable/CMakeLists.txt:app", path));
    TEST_ASSERT_EQUAL_STRING(" Debug", s_calls);
    static char made[CLI_PATH_MAX_LEN];
    VerbaLinea line = {made, sizeof(made), 0ULL};
    mmgr_line_put(&line, "build/Debug/app");
    (void)mmgr_line_finish(&line);
    (void)under_root(made, 1);
    TEST_ASSERT_TRUE(artifact_of("executable/CMakeLists.txt:app", path));
    (void)under_root("build/debug/app", 1);
    TEST_ASSERT_TRUE(artifact_of("executable/meson.build:app", path));
    s_artifact_found = 0;
    TEST_ASSERT_FALSE(artifact_of("executable/meson.build:app", path));
    // Meson's artifact takes no config, as its build type names its folder
    TEST_ASSERT_EQUAL_STRING(" Debug Debug meson meson", s_calls);
}

void test_go_npm_and_zig_artifacts_lie_where_their_builds_put_them(void)
{
    char path[CLI_PATH_MAX_LEN];
    // the host's pair names the artifact where the job names none, and no artifact lies there yet
    TEST_ASSERT_FALSE(artifact_of("executable/go.mod:app", path));
    static const char *const windows[4] = {"GOOS", "windows", "GOARCH", "amd64"};
    s_values = windows;
    (void)under_root("build/exe/windows-amd64/app.exe", 1);
    TEST_ASSERT_TRUE(artifact_of("executable/go.mod:app", path));
    (void)under_root(program_named("build/exe/app"), 1);
    TEST_ASSERT_TRUE(artifact_of("executable/package.json:app", path));
    (void)under_root(program_named("tool/zig-out/bin/app"), 1);
    TEST_ASSERT_TRUE(artifact_of("executable/tool/build.zig:app", path));
}

void test_a_pyinstaller_spec_names_the_folder_of_its_artifact(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(artifact_of("executable/app.spec:app", path));
    TEST_ASSERT_TRUE(why_holds("app.spec"));
    cli_unity_file(s_root, "app.spec", "a = Analysis()\n");
    (void)under_root("dist/app", 1);
    TEST_ASSERT_TRUE(artifact_of("executable/app.spec:app", path));
    s_spec_named = 0;
    TEST_ASSERT_FALSE(artifact_of("executable/app.spec:app", path));
}

// ---- the artifact of .NET ----

// the artifact of .NET for the project `name` from the lines of the case, into `path`: what the call answers
static int dotnet_of(const char *name, char *path)
{
    s_err_msg.at = 0ULL;
    return cli_dotnet_artifact(
        &(CliExecutablesNameOutErrMsgCtx){.name = name, .out = path, .err_msg = &s_err_msg, .lines = NULL});
}

void test_dotnet_s_artifact_comes_from_the_last_line_of_its_project(void)
{
    char path[CLI_PATH_MAX_LEN];
    static const char *const lines[5] = {"  app -> /old/app.dll", "noise", "  app -> /out/app.dll  ", "lib -> /x/",
                                         NULL};
    s_lines = lines;
    TEST_ASSERT_TRUE(dotnet_of("app", path));
    TEST_ASSERT_EQUAL_STRING(program_named("/out/app"), path);
    static const char *const published[2] = {"app -> /pub/", NULL};
    s_lines = published;
    TEST_ASSERT_TRUE(dotnet_of("app", path));
    TEST_ASSERT_EQUAL_STRING(program_named("/pub/app"), path);
    // a folder on the disk that the line names with no slash, and an assembly with no folder
    static char folder_line[CLI_PATH_MAX_LEN + 16u];
    VerbaLinea line = {folder_line, sizeof(folder_line), 0ULL};
    mmgr_line_put(&line, "app -> ");
    mmgr_line_put(&line, s_root);
    (void)mmgr_line_finish(&line);
    static const char *folder_lines[2] = {NULL, NULL};
    folder_lines[0] = folder_line;
    s_lines = folder_lines;
    TEST_ASSERT_TRUE(dotnet_of("app", path));
    TEST_ASSERT_EQUAL_STRING(under_root(program_named("app"), 0), path);
    static const char *const bare[2] = {"app -> app.DLL", NULL};
    s_lines = bare;
    TEST_ASSERT_TRUE(dotnet_of("app", path));
    TEST_ASSERT_EQUAL_STRING(program_named("app"), path);
    // a line of a file that is neither, which the call takes as it is
    static const char *const other[2] = {"app -> /out/app.so", NULL};
    s_lines = other;
    TEST_ASSERT_TRUE(dotnet_of("app", path));
    TEST_ASSERT_EQUAL_STRING("/out/app.so", path);
    // paths that miss an assembly by one byte each, and a folder of Windows
    static const char *const near[5] = {"/x.dlx", "/x.dxl", "/x.xll", "/xxdll", "a.d"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        static char near_line[64];
        VerbaLinea line_text = {near_line, sizeof(near_line), 0ULL};
        mmgr_line_put(&line_text, "app -> ");
        mmgr_line_put(&line_text, near[at]);
        (void)mmgr_line_finish(&line_text);
        static const char *near_lines[2] = {NULL, NULL};
        near_lines[0] = near_line;
        s_lines = near_lines;
        TEST_ASSERT_TRUE(dotnet_of("app", path));
        TEST_ASSERT_EQUAL_STRING(near[at], path);
    }
    static const char *const windows[2] = {"app -> C:\\pub\\", NULL};
    s_lines = windows;
    TEST_ASSERT_TRUE(dotnet_of("app", path));
    TEST_ASSERT_EQUAL_STRING(program_named("C:\\pub\\app"), path);
}

void test_dotnet_s_lines_with_no_line_of_the_project_say_so(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(dotnet_of("app", path));
    TEST_ASSERT_TRUE(why_holds("app"));
    static const char *const lines[3] = {"ap", "lib -> /x/lib.dll", NULL};
    s_lines = lines;
    TEST_ASSERT_FALSE(dotnet_of("app", path));
    // the cell of the lines refused
    s_refused_size = CLI_UNITY_LENGTH(lines[1]) + 1u;
    TEST_ASSERT_FALSE(dotnet_of("lib", path));
}

void test_a_job_of_dotnet_takes_its_artifact_from_its_lines(void)
{
    char path[CLI_PATH_MAX_LEN];
    static const char *const lines[2] = {"app -> /none/app.dll", NULL};
    s_lines = lines;
    TEST_ASSERT_FALSE(artifact_of("executable/app.csproj:app", path));
    TEST_ASSERT_TRUE(why_holds("/none/app"));
}

// ---- the cases of the first suite of executables.c ----

void test_a_dotnet_program_is_adjacent_the_assembly_built(void)
{
    static const char s_built[] = "  Hello -> C:/t/bin/Debug/net10.0/Hello.dll";
    char out[CLI_PATH_MAX_LEN];
    // the tree's own index reads the lines of the old suite's ring
    s_tree_own = 1;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    EMBED_CALL(cli_runner_lines.lines_append, CliRunnerLinesCfg, .lines = &s_run_lines, .text = s_built,
               .length = sizeof(s_built) - 1u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_executables_name_out_err_msg_internal.dotnet_artifact,
                                CliExecutablesNameOutErrMsgCtx, .name = "Hello", .lines = &s_run_lines, .out = out,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(program_in("C:/t/bin/Debug/net10.0/", "Hello"), out);
}

void test_a_dotnet_program_is_in_the_folder_published_to_the_last_line_first(void)
{
    static const char s_published[] = "  Hello -> C:/t/bin/Release/net10.0/win-x64/publish/";
    char out[CLI_PATH_MAX_LEN];
    // the tree's own index reads the lines of the old suite's ring
    s_tree_own = 1;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    EMBED_CALL(cli_runner_lines.lines_append, CliRunnerLinesCfg, .lines = &s_run_lines, .text = s_published,
               .length = sizeof(s_published) - 1u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_executables_name_out_err_msg_internal.dotnet_artifact,
                                CliExecutablesNameOutErrMsgCtx, .name = "Hello", .lines = &s_run_lines, .out = out,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(program_in("C:/t/bin/Release/net10.0/win-x64/publish/", "Hello"), out);
}
