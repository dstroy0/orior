// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settle.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/settle.c
//
// A run settles each file that it leaves with the tree. A changed file shows and takes an answer. A refused file goes
// back as the tree has it. A file that no step names settles as a named one does
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static char s_printed[4096];

static QueryRun s_run;

static int s_run_finished;

static int s_refused_restored;

static int s_accepted_left;

static int s_unnamed_left;

static int s_unnamed_refused;

static int s_missing_let_go;

static int s_refused_placed;

static int s_missing_unplaced;

static int s_empty_unplaced;

// the text that the run prints, put after the text before it with a line end
static void text_printed(const EachLineSizeCfg *args)
{
    VerbaLinea line = {s_printed, EMBED_SIZEOF(s_printed), CLI_UNITY_LENGTH(s_printed)};
    mmgr_line_put_n(&line, args->line, args->size);
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
}

// the answers in turn: no, then all
static QueryAnswer answered(const EachPathCfg *args)
{
    static const QueryAnswer s_answers[2] = {QUERY_ANSWER_NO, QUERY_ANSWER_ALL};
    unsigned int *const answer_index = args->context;
    const QueryAnswer answer = s_answers[(*answer_index < 2u) ? *answer_index : 1u];
    *answer_index += 1u;
    return answer;
}

// whether the run's current file at `path` contains `text`
static int current_is(const char *path, const char *text)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    return EMBED_CALL(query_count_name_internal.writer_current, QueryCountNameCtx, .writer = &s_run.writer,
                      .path = path, .bytes_u8s = &bytes, .size_pointer = &size) &&
           (size == CLI_UNITY_LENGTH(text)) &&
           (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = size}) == 0);
}

// whether the disk holds the file at `path` as the text `text`. EMBED_NULL for `text` asks whether the disk holds no
// file there
static int disk_is(const char *path, const char *text)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    const int is = (text == EMBED_NULL) ? (bytes == EMBED_NULL)
                                        : ((bytes != EMBED_NULL) && (size == CLI_UNITY_LENGTH(text)) &&
                                           (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = size}) == 0));
    if (bytes != EMBED_NULL)
    {
        platform_file_unmapped(bytes, size);
    }
    return is;
}

// A run over six files, the first refused and the rest accepted, once for the process. A step names the first three
// as files it may leave. No step names the last three, and the run files them all the same. The tree has no fifth file
// and no sixth file, and the run leaves the sixth file empty. The test ignored where the machine has no tree or no C
// compiler
static void run_settled(void)
{
    static const char *const s_names[6] = {"a.khw", "b.krs", "c.krs", "d.krf", "e.krf", "f.krf"};
    static const char *const s_tree[6] = {"tree", "tree", "same", "tree", EMBED_NULL, EMBED_NULL};
    static const char *const s_left[6] = {"run", "run", "same", "run", "run", ""};
    if (s_run_finished)
    {
        return;
    }
    char found[PATH_MAX_LEN];
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    QueryPrograms programs = query_on_path();
    char compiler[QUERY_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = programs.context,
                    .role = QUERY_ROLE_C, .path = compiler, .capacity = EMBED_SIZEOF(compiler), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no C compiler to build the writer with");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1ULL});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    char base[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    char files[6][QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/settle",
               .joined = base);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = base));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = "qry", .joined = folder);
    unsigned int answer_index = 0u;
    const QueryPrompter asker = {answered, &answer_index};
    QueryContext context = {s_root, &programs, {text_printed, EMBED_NULL}, QUERY_LEAVE_PROMPT, asker, {{0}}, 0u, ""};
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_folder_context_internal.run_start, QueryFolderContextCtx, .run = &s_run,
                                        .root = s_root, .folder = folder, .programs = &programs, .context = &context,
                                        .err_msg = &err_msg),
                             "a run starts");
    const char *paths[6];
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = s_names[at], .joined = files[at]);
        paths[at] = files[at];
        TEST_ASSERT_TRUE((s_tree[at] == EMBED_NULL) ||
                         EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = files[at],
                                    .bytes = s_tree[at], .size = CLI_UNITY_LENGTH(s_tree[at])));
        err_msg.at = 0ULL;
        (void)EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = &s_run.writer,
                         .path = files[at], .bytes = s_left[at], .size = CLI_UNITY_LENGTH(s_left[at]),
                         .err_msg = &err_msg);
    }
    EMBED_CALL(query_count_err_msg_internal.run_leave, QueryCountErrMsgCtx, .run = &s_run, .paths_characters = paths,
               .count = 3u);
    s_printed[0] = '\0';
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_context_err_msg_internal.leaves_settle, QueryContextErrMsgCtx,
                                        .run_read = &s_run, .leave = QUERY_LEAVE_PROMPT, .prompter = asker,
                                        .context = &context, .err_msg = &err_msg),
                             "the files are settled");
    s_refused_restored = current_is(files[0], "tree");
    s_accepted_left = current_is(files[1], "run");
    s_unnamed_left = current_is(files[3], "run");
    // The run settled again with none left. The second, fourth and fifth files go back as the tree has them. The tree
    // has no fifth file, and the run then holds none
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_context_err_msg_internal.leaves_settle, QueryContextErrMsgCtx,
                                        .run_read = &s_run, .leave = QUERY_LEAVE_NONE, .prompter = asker,
                                        .context = &context, .err_msg = &err_msg),
                             "the files are settled with none left");
    s_unnamed_refused = current_is(files[3], "tree");
    const unsigned char *missing = EMBED_NULL;
    unsigned long long missing_size = 0ULL;
    s_missing_let_go = !EMBED_CALL(query_count_name_internal.writer_current, QueryCountNameCtx, .writer = &s_run.writer,
                                   .path = files[4], .bytes_u8s = &missing, .size_pointer = &missing_size);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(query_context_err_msg_run_internal.run_stop, QueryContextErrMsgRunCtx, .run = &s_run,
                     .err_msg = &err_msg);
    // the writer placed the files as the run ended
    s_refused_placed = disk_is(files[3], "tree");
    s_missing_unplaced = disk_is(files[4], EMBED_NULL);
    s_empty_unplaced = disk_is(files[5], EMBED_NULL);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = base);
    s_run_finished = 1;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_refused_file_is_restored_as_the_tree_stores_it(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_refused_restored);
}

void test_a_file_after_all_is_answered_is_left_as_the_run_leaves_it(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_accepted_left);
}

void test_each_changed_file_is_displayed(void)
{
    run_settled();
    CLI_TEST_ASSERT_CONTAINS("a.khw:", s_printed);
    CLI_TEST_ASSERT_CONTAINS("b.krs:", s_printed);
}

void test_an_unchanged_file_is_skipped(void)
{
    run_settled();
    CLI_TEST_ASSERT_NOT_CONTAINS("c.krs", s_printed);
}

void test_a_filed_file_that_no_step_names_is_displayed(void)
{
    run_settled();
    CLI_TEST_ASSERT_CONTAINS("d.krf:", s_printed);
}

void test_a_filed_file_that_no_step_names_takes_the_answer_in_force(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_unnamed_left);
}

void test_a_filed_file_that_no_step_names_is_restored_where_none_is_left(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_unnamed_refused);
}

void test_a_refused_file_goes_to_the_tree_as_the_tree_has_it(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_refused_placed);
}

void test_a_refused_file_that_the_tree_lacks_is_no_file_of_the_run(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_missing_let_go);
}

void test_a_refused_file_that_the_tree_lacks_does_not_go_to_the_tree(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_missing_unplaced);
}

void test_an_empty_file_that_the_tree_lacks_is_refused_and_does_not_go_to_the_tree(void)
{
    run_settled();
    TEST_ASSERT_TRUE(s_empty_unplaced);
}
