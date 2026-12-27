// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_checkers.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/checkers.c
//
// A manifest of the case names the checkers. Stand-ins take the trust of a tree, the PATH and the program found on it.
// They also take the run of the checker and the read of its findings. The JSON, the words and the files stay the
// tree's own
#include "includes/develop/toolchains/toolchains.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/machine/trust.h"
#include "ui/cli/src/toolchains/checkers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the manifest that the call reads, as JSON. EMBED_NULL reads the tree's own manifest
static const char *s_manifest;

static unsigned int manifest_given(const ToolchainsJsonNodesMoreCfg *args)
{
    if (s_manifest == EMBED_NULL)
    {
        return EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg, .json_out = args->json_out,
                          .nodes_more = args->nodes_more, .text_more = args->text_more);
    }
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->json_out,
                      .text = s_manifest, .size = CLI_UNITY_LENGTH(s_manifest), .err_msg = &err_msg,
                      .owner = g_toolchains_owner);
}

// whether the trust of the tree blocks its checkers
static int s_blocked;

static int block_given(const CliTrustTreeWordsCfg *args)
{
    (void)args;
    return s_blocked;
}

// the folder that the toolchain's search finds, "" for none, and whether its program is there
static const char *s_folder;
static int s_program_there;

static char (*path_allocated_given(unsigned int *count, const CellOwner *owner)) [PATH_MAX_LEN] {
    (void)owner;
    *count = 0u;
    return EMBED_NULL;
}

static void find_given(const ToolchainsJsonCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->folder, .src = s_folder, .cap = PATH_MAX_LEN});
}

static int program_in_given(const ToolchainsDirCfg *args)
{
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->dir);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->names[0]);
    (void)mmgr_line_finish(&line);
    return s_program_there;
}

static void run_path_given(const ToolchainsCountPathCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "/bin", .cap = args->size});
}

// Whether the checker starts, what it writes on its output and its errors, and the words and the input of its run
static int s_starts;
static const char *s_out;
static const char *s_err;
static char s_words_seen[4096];
static unsigned int s_count_seen;
static char s_input_seen[64];

// `text` in a cell of the runs, as a run's output holds it
static char *run_text(const char *text, unsigned long long *size)
{
    *size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->temporary_buf_alloc(*size + 1ULL, g_runs_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = *size + 1ULL});
    return cell;
}

static int feed_given(const WordsCtx *args)
{
    VerbaLinea line = {s_words_seen, EMBED_SIZEOF(s_words_seen), 0ULL};
    s_count_seen = 0u;
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
        s_count_seen += 1u;
    }
    (void)mmgr_line_finish(&line);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_input_seen,
                                         .src = (args->input != EMBED_NULL) ? args->input : "(none)",
                                         .cap = EMBED_SIZEOF(s_input_seen)});
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "not runnable");
        return 0;
    }
    args->run_result->out = run_text(s_out, &args->run_result->out_size);
    args->run_result->err = run_text(s_err, &args->run_result->err_size);
    return 1;
}

// the findings that the read gives: two files, and three findings of which the second file holds one
static void read_given(const CliCheckersNameCtx *args)
{
    CliFindings *const findings = args->findings;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = findings->path[0], .src = "a.c", .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = findings->path[1], .src = "b.c", .cap = PATH_MAX_LEN});
    static const char text[] = "{\"a\":1}{\"b\":2}{\"c\":3}";
    memor.cpy(&(MemoriaCfg){.dst = findings->text, .src = text, .bytes = EMBED_SIZEOF(text) - 1u});
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        findings->file_of[at] = (at == 1u) ? 1u : 0u;
        findings->start[at] = 7u * at;
        findings->length[at] = 7u;
    }
    findings->findings = 3u;
    findings->files = 2u;
}

static const ToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};
static const CliTrustTreeWordsNs s_test_trust = {.block = block_given};
static const ToolchainsJsonNs s_test_find = {.find = find_given};
static const ToolchainsDirNs s_test_program_in = {.program_in = program_in_given};
static const ToolchainsCountPathNs s_test_run_path = {.run_path = run_path_given};
static const WordsNs s_test_words = {.run_result_free = runner_run_result_free, .run_result_feed = feed_given};
static const CliCheckersNameNsTable s_test_read = {.read = read_given};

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

// the source compiled here, with the test's manifest, trust, toolchain, run, read and guard
#define g_platform_guard s_test_guard
#define toolchains_json_nodes_more s_test_manifest
#define cli_trust_tree_words s_test_trust
#define toolchains_path_allocated path_allocated_given
#define toolchains_json s_test_find
#define toolchains_dir s_test_program_in
#define toolchains_count_path s_test_run_path
#define words_internal s_test_words
#define cli_checkers_name_internal s_test_read
#include "ui/cli/src/toolchains/checkers.c"
#undef g_platform_guard
#undef toolchains_json_nodes_more
#undef cli_trust_tree_words
#undef toolchains_path_allocated
#undef toolchains_json
#undef toolchains_dir
#undef toolchains_count_path
#undef words_internal
#undef cli_checkers_name_internal

// The manifest of the case: a checker of files that reads its input, and a toolchain with no checker. Then a checker
// that reads lines and checks no tree
#define TEST_MANIFEST                                                                                                  \
    "[{\"id\":\"lint\",\"name\":\"Lint\",\"checker\":{\"program\":\"lint\",\"args\":[\"--check\",\"{file}\",5],"       \
    "\"tree\":[\"--all\"],\"stdin\":true,\"languages\":[\"c\",7,\"cpp\"]}},"                                           \
    "{\"id\":\"plain\",\"name\":\"Plain\"},"                                                                           \
    "{\"id\":\"tree\",\"name\":\"Tree Check\",\"checker\":{\"program\":\"t\",\"args\":[\"{file}\"],\"reads\":"         \
    "\"lines\"}}]"

// the folder of the case, the file checked, and what a check wrote and why it failed
static char s_root[PATH_MAX_LEN];
static char s_file[PATH_MAX_LEN];
static char s_out_text[4096];
static VerbaLinea s_written = {s_out_text, EMBED_SIZEOF(s_out_text), 0ULL};
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// the file of the case checked by `id`, with `text` given where it is not EMBED_NULL: 1 where it checked, else 0
static int file_checked(const char *id, const char *text)
{
    s_written.at = 0ULL;
    s_err_msg.at = 0ULL;
    const int checked =
        cli_checkers_check_file(&(CliCheckersOutCfg){.id = id,
                                                     .out = &s_written,
                                                     .root = s_root,
                                                     .path = s_file,
                                                     .text = text,
                                                     .length = (text != EMBED_NULL) ? CLI_UNITY_LENGTH(text) : 0ULL,
                                                     .err_msg = &s_err_msg});
    (void)mmgr_line_finish(&s_written);
    (void)mmgr_line_finish(&s_err_msg);
    return checked;
}

// the tree of the case checked by `id`: 1 where it checked, else 0
static int tree_checked(const char *id)
{
    s_written.at = 0ULL;
    s_err_msg.at = 0ULL;
    const int checked = cli_checkers_check_tree(
        &(CliCheckersOutCfg){.id = id, .out = &s_written, .root = s_root, .err_msg = &s_err_msg});
    (void)mmgr_line_finish(&s_written);
    (void)mmgr_line_finish(&s_err_msg);
    return checked;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_manifest = TEST_MANIFEST;
    s_blocked = 0;
    s_folder = "/opt/lint";
    s_program_there = 1;
    s_starts = 1;
    s_out = "[]";
    s_err = "";
    s_words_seen[0] = '\0';
    s_count_seen = 0u;
    s_input_seen[0] = '\0';
    cli_unity_folder("checkers", s_root);
    cli_unity_file(s_root, "a.c", "int a;\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "a.c", .joined = s_file);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- the manifest's checkers ----

void test_a_checker_is_found_by_its_id_or_its_name_whatever_the_case(void)
{
    char id[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "  LINT \t", .id_out = id}));
    TEST_ASSERT_EQUAL_STRING("lint", id);
    TEST_ASSERT_TRUE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "tree check", .id_out = id}));
    TEST_ASSERT_EQUAL_STRING("tree", id);
    TEST_ASSERT_FALSE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "plain", .id_out = id}));
    TEST_ASSERT_FALSE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "none", .id_out = id}));
}

// a manifest of two checkers by name: Fits, whose id fills the room less its NUL, then Long, whose id passes it
static char s_long_manifest[1024];

void test_a_checker_whose_id_passes_the_room_of_an_id_is_none(void)
{
    VerbaLinea line = {s_long_manifest, EMBED_SIZEOF(s_long_manifest), 0ULL};
    mmgr_line_put(&line, "[{\"id\":\"");
    for (unsigned int at = 0u; (at + 1u) < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'a');
    }
    mmgr_line_put(&line, "\",\"name\":\"Fits\",\"checker\":{\"program\":\"f\"}},{\"id\":\"");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'b');
    }
    mmgr_line_put(&line, "\",\"name\":\"Long\",\"checker\":{\"program\":\"l\"}}]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    s_manifest = s_long_manifest;
    char id[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "fits", .id_out = id}));
    TEST_ASSERT_EQUAL_UINT64(NAME_MAX_LEN - 1u, cellul.len(&(CatenaFinitaCfg){.src = id, .cap = NAME_MAX_LEN}));
    TEST_ASSERT_FALSE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "long", .id_out = id}));
}

void test_a_checker_s_spec_tells_its_tree_its_input_and_its_languages(void)
{
    TEST_ASSERT_TRUE(cli_checkers_reads_tree(&(CliCheckersCfg){.id = "lint"}));
    TEST_ASSERT_FALSE(cli_checkers_reads_tree(&(CliCheckersCfg){.id = "tree"}));
    TEST_ASSERT_TRUE(cli_checkers_reads_input(&(CliCheckersCfg){.id = "lint"}));
    TEST_ASSERT_FALSE(cli_checkers_reads_input(&(CliCheckersCfg){.id = "tree"}));
    TEST_ASSERT_TRUE(cli_checkers_checks(&(CliCheckersCfg){.id = "lint", .language = "cpp"}));
    TEST_ASSERT_FALSE(cli_checkers_checks(&(CliCheckersCfg){.id = "lint", .language = "go"}));
    TEST_ASSERT_FALSE(cli_checkers_checks(&(CliCheckersCfg){.id = "none", .language = "c"}));
}

void test_each_ask_with_no_cell_for_its_work_answers_no(void)
{
    s_refused_size = EMBED_SIZEOF(CliCheckWorkState);
    char id[NAME_MAX_LEN];
    TEST_ASSERT_FALSE(cli_checkers_by_name(&(CliCheckersNameCfg){.name = "lint", .id_out = id}));
    TEST_ASSERT_FALSE(cli_checkers_reads_tree(&(CliCheckersCfg){.id = "lint"}));
    TEST_ASSERT_FALSE(cli_checkers_reads_input(&(CliCheckersCfg){.id = "lint"}));
    TEST_ASSERT_FALSE(cli_checkers_checks(&(CliCheckersCfg){.id = "lint", .language = "c"}));
    TEST_ASSERT_FALSE(file_checked("lint", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("checkers.not-enough-memory-check"), s_why);
    TEST_ASSERT_FALSE(tree_checked("lint"));
}

// ---- a check of a file ----

void test_a_file_is_checked_through_its_input_and_its_findings_go_by_file(void)
{
    TEST_ASSERT_TRUE(file_checked("lint", EMBED_NULL));
    // the program, the words with {file} filled, a word that is no string left out
    VerbaLinea expected_words = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    mmgr_line_put(&expected_words, "/opt/lint/lint --check ");
    mmgr_line_put(&expected_words, s_file);
    (void)mmgr_line_finish(&expected_words);
    TEST_ASSERT_EQUAL_STRING(s_why, s_words_seen);
    TEST_ASSERT_EQUAL_STRING("int a;\n", s_input_seen);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_out_text, .cap = EMBED_SIZEOF(s_out_text), .other = "[\"b.c\",[{\"b\":2}]]]", .other_cap = 20u}));
}

void test_a_file_checked_with_its_text_given_reads_that_text(void)
{
    TEST_ASSERT_TRUE(file_checked("lint", "given"));
    TEST_ASSERT_EQUAL_STRING("given", s_input_seen);
    // a file that the disk lacks goes on the input as no bytes
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "none.c", .joined = s_file);
    TEST_ASSERT_TRUE(file_checked("lint", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_input_seen);
    // a checker that reads no input takes none
    TEST_ASSERT_TRUE(file_checked("tree", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("(none)", s_input_seen);
}

void test_a_check_of_a_checker_that_the_manifest_lacks_says_so(void)
{
    TEST_ASSERT_FALSE(file_checked("none", EMBED_NULL));
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = s_why, .cap = EMBED_SIZEOF(s_why), .other = "none", .other_cap = 5u}) != EMBED_NULL);
}

void test_a_check_in_a_tree_that_its_trust_blocks_does_not_run(void)
{
    s_blocked = 1;
    TEST_ASSERT_FALSE(file_checked("lint", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_words_seen);
}

void test_a_check_whose_program_is_not_found_says_so(void)
{
    s_folder = "";
    TEST_ASSERT_FALSE(file_checked("lint", EMBED_NULL));
    s_folder = "/opt/lint";
    s_program_there = 0;
    TEST_ASSERT_FALSE(file_checked("lint", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_words_seen);
}

void test_a_checker_that_does_not_start_says_why(void)
{
    s_starts = 0;
    TEST_ASSERT_FALSE(file_checked("lint", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("/opt/lint/lint: not runnable", s_why);
}

void test_a_checker_that_writes_only_errors_says_the_last_of_them(void)
{
    s_out = " \n";
    s_err = "first\n  the last line  \n\n";
    TEST_ASSERT_FALSE(file_checked("lint", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("Lint: the last line", s_why);
    // a checker that reads lines reads its errors as findings, and blank output with blank errors is no failure
    TEST_ASSERT_TRUE(file_checked("tree", EMBED_NULL));
    s_err = "\t";
    TEST_ASSERT_TRUE(file_checked("lint", EMBED_NULL));
    s_out = "x";
    s_err = "e";
    TEST_ASSERT_TRUE(file_checked("lint", EMBED_NULL));
    // output of a byte below the tab is no blank, as UTF-8's bytes past ASCII are none
    s_out = "\x01";
    TEST_ASSERT_TRUE(file_checked("lint", EMBED_NULL));
    s_out = "\xc3\xa9";
    TEST_ASSERT_TRUE(file_checked("lint", EMBED_NULL));
}

void test_a_checker_s_words_stop_at_their_bound_and_drop_one_past_its_room(void)
{
    static char manifest[1u << 17u];
    VerbaLinea text = {manifest, EMBED_SIZEOF(manifest), 0ULL};
    mmgr_line_put(&text, "[{\"id\":\"many\",\"checker\":{\"program\":\"m\",\"args\":[");
    for (unsigned int at = 0u; at < WORDS_MAX + 4u; at += 1u)
    {
        mmgr_line_put(&text, (at > 0u) ? ",\"w\"" : "\"w\"");
    }
    mmgr_line_put(&text, "]}},{\"id\":\"long\",\"checker\":{\"program\":\"l\",\"args\":[\"a\",\"");
    for (unsigned int at = 0u; at < WORDS_TEXT; at += 1u)
    {
        mmgr_line_ch(&text, 'x');
    }
    mmgr_line_put(&text, "\"]}}]");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&text));
    s_manifest = manifest;
    TEST_ASSERT_TRUE(file_checked("many", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(WORDS_MAX + 1u, s_count_seen);
    TEST_ASSERT_TRUE(file_checked("long", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(2u, s_count_seen);
}

// ---- a check of the tree ----

void test_the_tree_is_checked_with_its_own_words(void)
{
    TEST_ASSERT_TRUE(tree_checked("lint"));
    TEST_ASSERT_EQUAL_STRING("/opt/lint/lint --all", s_words_seen);
    TEST_ASSERT_EQUAL_STRING("(none)", s_input_seen);
    TEST_ASSERT_EQUAL_STRING("[[\"a.c\",[{\"a\":1},{\"c\":3}]],[\"b.c\",[{\"b\":2}]]]", s_out_text);
    s_starts = 0;
    TEST_ASSERT_FALSE(tree_checked("lint"));
}

void test_a_checker_that_does_not_check_the_tree_finds_nothing_there(void)
{
    TEST_ASSERT_TRUE(tree_checked("tree"));
    TEST_ASSERT_EQUAL_STRING("[]", s_out_text);
    TEST_ASSERT_EQUAL_STRING("", s_words_seen);
}

// ---- the case of the first suite of checkers.c ----

void test_a_checker_reads_its_input_or_a_tree_as_its_spec_says(void)
{
    // the tree's own manifest, whose ruff reads its input and mypy reads a tree alone
    s_manifest = EMBED_NULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_checkers.reads_input, CliCheckersCfg, .id = "ruff"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_checkers.reads_tree, CliCheckersCfg, .id = "ruff"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_checkers.reads_input, CliCheckersCfg, .id = "mypy"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_checkers.reads_tree, CliCheckersCfg, .id = "mypy"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_checkers.reads_input, CliCheckersCfg, .id = "no-such-checker"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_checkers.reads_tree, CliCheckersCfg, .id = "no-such-checker"));
}
