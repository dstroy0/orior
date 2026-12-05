// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/runs/query_write.c
//
// Its cases come from the first suite test_query_words.
//
// test_query_words.c: the words of `imp protocol`: the list names every loop once; leave is read off the words; a loop
// missing a program reports it and starts no run; an unknown command is refused with the list; the table's whole names
// are those with every type; the steps run the protocol in order; the base is the one word the cross accepts; the
// readings of a table are distinguished from a pull; the version and the architectures are read off nvcc; the query's
// words are read and a file not there is reported; and the writers read their words
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/query/src/learn/tables_internal.h"
#include "ui/query/src/query_loops.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

static char s_error[1024];

static char s_query_root[QUERY_PATH_MAX_LEN];

static char s_out[1024];

// the files of the table at `root`, each empty
static void table_written(const char *root, const char *const *files, unsigned int count)
{
    char table[QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = QUERY_TABLE, .joined = table);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = root);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = table);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = table, .relative = files[at], .joined = path);
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                         .size = 0ULL);
    }
}

// a table of whole languages and parts written at s_query_root
static void query_table_written(void)
{
    static const char *const s_coordinates[9] = {"Lstar.klq", "cu.klm",    "cu.krs",    "sass.klm", "sass.krs",
                                                 "sm_86.khw", "sm_86.kqr", "sm_86.ksc", "c.krs"};
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "build/query_test/query_values",
               .joined = s_query_root);
    table_written(s_query_root, s_coordinates, 9u);
}

// the query's words read at s_query_root: 1 with its names joined by `,` and `dry` after a `|` in s_out, or 0 with why
// in s_out
static int query_words_read(const char *const *words, unsigned int count)
{
    QueryContext context;
    memor.set(&(MemoriaCfg){.dst = &context, .val = 0, .bytes = sizeof(context)});
    context.root = s_query_root;
    const char *names[3] = {NULL, NULL, NULL};
    unsigned int named = 0u;
    int dry = 0;
    VerbaLinea out_line = {s_out, sizeof(s_out), 0ULL};
    const int read = EMBED_CALL(query_loops_err_msg_context_words.query_words, QueryLoopsErrMsgContextWordsCfg,
                                .context_read = &context, .words = words, .count = count, .names_characters = names,
                                .named_u32s = &named, .dry_pointer = &dry, .err_msg = &out_line);
    if (read)
    {
        out_line.at = 0ULL;
        for (unsigned int at = 0u; at < named; at += 1u)
        {
            mmgr_line_put(&out_line, (at > 0u) ? "," : "");
            mmgr_line_put(&out_line, names[at]);
        }
        mmgr_line_put(&out_line, dry ? "|dry" : "|");
    }
    (void)mmgr_line_finish(&out_line);
    return read;
}

void setUp(void)
{
    char found[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    if (s_ready)
    {
        return;
    }
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1u});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_ready = 1;
}

void tearDown(void)
{
}

void test_a_query_reads_two_languages(void)
{
    static const char *const s_two[2] = {"--cu", "--sass"};
    query_table_written();
    TEST_ASSERT_TRUE(query_words_read(s_two, 2u));
    TEST_ASSERT_EQUAL_STRING("cu,sass|", s_out);
}

void test_a_query_reads_two_languages_and_a_part(void)
{
    static const char *const s_three[3] = {"--cu", "--sass", "--sm_86"};
    query_table_written();
    TEST_ASSERT_TRUE(query_words_read(s_three, 3u));
    TEST_ASSERT_EQUAL_STRING("cu,sass,sm_86|", s_out);
}

void test_a_query_reads_the_windows_flags_and_dry(void)
{
    static const char *const s_flags[7] = {"--from", "cu", "--to", "sass", "--part", "sm_86", "--dry"};
    query_table_written();
    TEST_ASSERT_TRUE(query_words_read(s_flags, 7u));
    TEST_ASSERT_EQUAL_STRING("cu,sass,sm_86|dry", s_out);
}

void test_words_not_a_querys_are_refused(void)
{
    static const char *const s_one[1] = {"--cu"};
    static const char *const s_plain[2] = {"cu", "--sass"};
    static const char *const s_more[4] = {"--cu", "--sass", "--sm_86", "--more"};
    static const char *const s_path[2] = {"--../cu", "--sass"};
    query_table_written();
    TEST_ASSERT_FALSE(query_words_read(s_one, 1u));
    TEST_ASSERT_FALSE(query_words_read(s_plain, 2u));
    TEST_ASSERT_FALSE(query_words_read(s_more, 4u));
    TEST_ASSERT_FALSE(query_words_read(s_path, 2u));
}

void test_a_dry_query_needs_a_part_for_its_pairs(void)
{
    static const char *const s_dry[3] = {"--cu", "--sass", "--dry"};
    query_table_written();
    TEST_ASSERT_FALSE(query_words_read(s_dry, 3u));
}

void test_a_parts_files_not_there_are_reported(void)
{
    static const char *const s_short[3] = {"--cu", "--sass", "--sm_89"};
    query_table_written();
    TEST_ASSERT_FALSE(query_words_read(s_short, 3u));
    CLI_TEST_ASSERT_CONTAINS("sm_89.khw", s_out);
    CLI_TEST_ASSERT_CONTAINS("sm_89.kqr", s_out);
    CLI_TEST_ASSERT_CONTAINS("sm_89.ksc", s_out);
    CLI_TEST_ASSERT_NOT_CONTAINS("cu.klm", s_out);
}

void test_a_languages_files_not_there_are_reported(void)
{
    static const char *const s_host[3] = {"--c", "--rs", "--host"};
    query_table_written();
    TEST_ASSERT_FALSE(query_words_read(s_host, 3u));
    CLI_TEST_ASSERT_CONTAINS("c.klm", s_out);
    CLI_TEST_ASSERT_NOT_CONTAINS("c.krs", s_out);
    CLI_TEST_ASSERT_CONTAINS("rs.krs", s_out);
    CLI_TEST_ASSERT_CONTAINS("host.khw", s_out);
}

void test_the_bridges_writer_is_over_the_rulesets_named_or_all(void)
{
    static const char *const s_bridge[3] = {"bridge", "cu.krs", "c.krs"};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_EQUAL_INT(QUERY_WRITE_BRIDGE,
                          EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg, .words = s_bridge,
                                     .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT(QUERY_WRITE_BRIDGE,
                          EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg, .words = s_bridge,
                                     .count = 3u, .err_msg = &err_msg));
}

void test_the_rulesets_and_the_machine_files_writers_are_read(void)
{
    static const char *const s_krs[2] = {"krs", "more"};
    static const char *const s_gsm[1] = {"gsm"};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_EQUAL_INT(QUERY_WRITE_KRS, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                                      .words = s_krs, .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT(QUERY_WRITE_GSM, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                                      .words = s_gsm, .count = 1u, .err_msg = &err_msg));
}

void test_no_other_writer_is_read(void)
{
    static const char *const s_krs[2] = {"krs", "more"};
    static const char *const s_kdm[1] = {"kdm"};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                            .words = s_krs, .count = 2u, .err_msg = &err_msg));
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                            .words = s_kdm, .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                            .words = NULL, .count = 0u, .err_msg = &err_msg));
}
