// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/query_write.c
//
// Its cases come from the first suite test_query_words.
//
// test_query_words.c: the words of `imp protocol`. The list names every loop once. The words give the leave. A loop
// that has no program reports it and starts no run. An unknown command gets a refusal with the list. The table's whole
// names are those with every type.
//
// The steps run the protocol in order. The cross accepts the base word and no other.
// The readings of a table differ from a pull. nvcc gives the version and the architectures. The query reads its words
// and reports a file that is not there. The writers read their words
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/tables_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void write_set_up(void);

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
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = QUERY_TABLE, .joined = table);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = root);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = table);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = table, .relative = files[at], .joined = path);
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                         .size = 0ULL);
    }
}

// a table of whole languages and parts written at s_query_root
static void query_table_written(void)
{
    static const char *const s_coordinates[9] = {"Lstar.klq", "cu.klm",    "cu.krs",    "sass.klm", "sass.krs",
                                                 "sm_86.khw", "sm_86.kqr", "sm_86.ksc", "c.krs"};
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/query_values",
               .joined = s_query_root);
    table_written(s_query_root, s_coordinates, 9u);
}

// the query's words read at s_query_root: 1 with its names joined by `,` and `dry` after a `|` in s_out, or 0 with why
// in s_out
static int query_words_read(const char *const *words, unsigned int count)
{
    QueryContext context;
    memor.set(&(MemoriaCfg){.dst = &context, .val = 0, .bytes = EMBED_SIZEOF(context)});
    context.root = s_query_root;
    const char *names[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    unsigned int named = 0u;
    int dry = 0;
    VerbaLinea out_line = {s_out, EMBED_SIZEOF(s_out), 0ULL};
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
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    write_set_up();
    if (s_ready)
    {
        return;
    }
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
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
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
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
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_EQUAL_INT(QUERY_WRITE_KRS, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                                      .words = s_krs, .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_INT(QUERY_WRITE_GSM, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                                      .words = s_gsm, .count = 1u, .err_msg = &err_msg));
}

void test_no_other_writer_is_read(void)
{
    static const char *const s_krs[2] = {"krs", "more"};
    static const char *const s_kdm[1] = {"kdm"};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                            .words = s_krs, .count = 2u, .err_msg = &err_msg));
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                            .words = s_kdm, .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg,
                                            .words = EMBED_NULL, .count = 0u, .err_msg = &err_msg));
}

void test_flags_that_are_unknown_have_no_word_or_lead_with_another_are_read_so(void)
{
    query_table_written();
    static const char *const s_unknown[4] = {"--from", "cu", "--bogus", "x"};
    TEST_ASSERT_FALSE(query_words_read(s_unknown, 4u));
    static const char *const s_no_word[3] = {"--from", "cu", "--to"};
    TEST_ASSERT_FALSE(query_words_read(s_no_word, 3u));
    static const char *const s_two[4] = {"--to", "sass", "--from", "cu"};
    TEST_ASSERT_TRUE(query_words_read(s_two, 4u));
    TEST_ASSERT_EQUAL_STRING("cu,sass|", s_out);
    static const char *const s_part_first[6] = {"--part", "sm_86", "--to", "sass", "--from", "cu"};
    TEST_ASSERT_TRUE(query_words_read(s_part_first, 6u));
    TEST_ASSERT_EQUAL_STRING("cu,sass,sm_86|", s_out);
    static const char *const s_empty[2] = {"--", "--sass"};
    TEST_ASSERT_FALSE(query_words_read(s_empty, 2u));
    static const char *const s_dry_alone[1] = {"--dry"};
    TEST_ASSERT_FALSE(query_words_read(s_dry_alone, 1u));
}

void test_words_past_a_querys_room_are_dropped(void)
{
    query_table_written();
    static const char *s_many[QUERY_WORDS_MAX + 2u];
    s_many[0] = "--cu";
    s_many[1] = "--sass";
    s_many[2] = "--sm_86";
    for (unsigned int at = 3u; at < (QUERY_WORDS_MAX + 2u); at += 1u)
    {
        s_many[at] = "--dry";
    }
    // the plain words come first, and every --dry is no plain word
    TEST_ASSERT_TRUE(query_words_read(s_many, QUERY_WORDS_MAX + 2u));
    static const char *s_past[QUERY_WORDS_MAX + 2u];
    for (unsigned int at = 0u; at < (QUERY_WORDS_MAX + 2u); at += 1u)
    {
        s_past[at] = "--cu";
    }
    TEST_ASSERT_FALSE(query_words_read(s_past, QUERY_WORDS_MAX + 2u));
}

void test_a_query_table_with_no_bridge_reports_it(void)
{
    static const char *const s_files[4] = {"cu.klm", "cu.krs", "sass.klm", "sass.krs"};
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/query_values",
               .joined = s_query_root);
    table_written(s_query_root, s_files, 4u);
    static const char *const s_two[2] = {"--cu", "--sass"};
    TEST_ASSERT_FALSE(query_words_read(s_two, 2u));
    CLI_TEST_ASSERT_CONTAINS(QUERY_TABLE "/Lstar.klq", s_out);
    static const char *const s_other[2] = {"--cu", "--rs"};
    TEST_ASSERT_FALSE(query_words_read(s_other, 2u));
    CLI_TEST_ASSERT_CONTAINS(QUERY_TABLE "/rs.krs, " QUERY_TABLE "/Lstar.klq", s_out);
}

// ---- the writers' runs and the query's ----
//
// Stand-ins take the writers' tools, their runs, the files a run reads and the part's pairs. Each stand-in is a step by
// a name, and the step named in s_refused fails. The tree of the case, its table and its paths stay the tree's own

// the steps taken, each a word after a space
static char s_calls[8192];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `word` is among the steps taken
static int called_any(const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_calls,
                                          .cap = EMBED_SIZEOF(s_calls),
                                          .other = word,
                                          .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

// The step that fails, EMBED_NULL for none. Then the code that a writer ends with, and the code of the part's pairs.
// Last, the count of the files that the last run read
static const char *s_refused;
static long long s_code;
static int s_pairs_code;
static unsigned int s_read_count;

// the step `step` taken: whether it fails, with why into `err_msg` where the caller gives one
static int refused(const char *step, VerbaLinea *err_msg)
{
    called(step);
    const int fails =
        (s_refused != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_refused, .cap = 64u});
    if (fails && (err_msg != EMBED_NULL))
    {
        mmgr_line_put(err_msg, "no ");
        mmgr_line_put(err_msg, step);
    }
    return fails;
}

// the step of a tool is "tool:" and its name
static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = args->name, .cap = QUERY_PATH_MAX_LEN});
    char step[64];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "tool:");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return !refused(step, args->err_msg);
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    called(args->folder);
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

static int read_given(const QueryCountErrMsgCtx *args)
{
    s_read_count = args->count;
    return !refused("read", args->err_msg);
}

// a writer's run, its words after its program each a step
static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    const int fails = refused(args->name, args->err_msg);
    for (unsigned int at = 1u; args->words[at] != EMBED_NULL; at += 1u)
    {
        called(args->words[at]);
    }
    *args->code = s_code;
    return !fails;
}

static int pairs_given(const QueryLoopsContextErrMsgPartCfg *args)
{
    called("pairs");
    called(args->part);
    called(args->to);
    called(args->dry ? "dry" : "live");
    return s_pairs_code;
}

static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryCountErrMsgNs s_test_read = {.run_read = read_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryLoopsContextErrMsgPartNs s_test_pairs = {.pairs_pair = pairs_given};

// the source compiled here, with the test's steps
#define query_loops_err_msg_context s_test_tools
#define query_loops_context_run s_test_run
#define query_count_err_msg_internal s_test_read
#define query_loops_context_err_msg_name_run s_test_runs
#define query_loops_context_err_msg_part s_test_pairs
#include "includes/develop/runs/query_write.c"
#undef query_loops_err_msg_context
#undef query_loops_context_run
#undef query_count_err_msg_internal
#undef query_loops_context_err_msg_name_run
#undef query_loops_context_err_msg_part

// the tree of the case, its context and why a call failed
static char s_tree[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void write_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_code = 0LL;
    s_pairs_code = 0;
    s_read_count = 0u;
    cli_unity_folder("query_write", s_tree);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_tree;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// the write run with `count` `words`: the code it answers
static int written(const char *const *words, unsigned int count)
{
    s_err.at = 0ULL;
    return query_write_run(&(QueryLoopCfg){.context = &s_context, .words = words, .count = count, .err_msg = &s_err});
}

void test_the_bridge_is_written_over_the_default_rulesets_or_those_named(void)
{
    static const char *const s_bridge[1] = {"bridge"};
    s_code = 3LL;
    TEST_ASSERT_EQUAL_INT(3, written(s_bridge, 1u));
    TEST_ASSERT_EQUAL_UINT(4u, s_read_count);
    TEST_ASSERT_TRUE(called_any(" tool:orior_klq_write build/engine/klq/qry start read orior_klq_write "));
    TEST_ASSERT_TRUE(called_any(" cu.krs sass.krs openqasm2_0.krs end"));
    write_set_up();
    static const char *const s_named[3] = {"bridge", "cu.krs", "c.krs"};
    TEST_ASSERT_EQUAL_INT(0, written(s_named, 3u));
    TEST_ASSERT_EQUAL_UINT(3u, s_read_count);
    TEST_ASSERT_TRUE(called_any(" cu.krs c.krs end"));
}

void test_the_bridge_takes_its_room_of_rulesets_and_drops_the_rest(void)
{
    static const char *s_many[QUERY_RULESETS_MAX + 3u];
    s_many[0] = "bridge";
    for (unsigned int at = 1u; at < (QUERY_RULESETS_MAX + 3u); at += 1u)
    {
        s_many[at] = "r.krs";
    }
    TEST_ASSERT_EQUAL_INT(0, written(s_many, QUERY_RULESETS_MAX + 3u));
    TEST_ASSERT_EQUAL_UINT(QUERY_RULESETS_MAX + 1u, s_read_count);
}

void test_the_bridge_is_not_written_where_a_step_fails(void)
{
    static const char *const s_bridge[1] = {"bridge"};
    static const char *const s_steps[5] = {"tool:orior_klq_write", "start", "read", "orior_klq_write", "end"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        write_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, written(s_bridge, 1u));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
}

void test_the_rulesets_and_the_machine_files_writers_run_over_the_parts_files(void)
{
    static const char *const s_krs[1] = {"krs"};
    s_code = 2LL;
    TEST_ASSERT_EQUAL_INT(2, written(s_krs, 1u));
    TEST_ASSERT_EQUAL_UINT(7u, s_read_count);
    TEST_ASSERT_TRUE(called_any(" tool:orior_krs_write tool:orior_khw_machine_write build/engine/krs/qry start read "
                                "orior_krs_write sass sm_86 "));
    TEST_ASSERT_TRUE(called_any("/cu.krs end"));
    write_set_up();
    static const char *const s_gsm[1] = {"gsm"};
    TEST_ASSERT_EQUAL_INT(0, written(s_gsm, 1u));
    TEST_ASSERT_EQUAL_UINT(3u, s_read_count);
    TEST_ASSERT_TRUE(called_any(" tool:orior_gsm_write tool:orior_khw_machine_write build/engine/gsm/qry start read "
                                "orior_gsm_write sm_86 "));
    TEST_ASSERT_TRUE(called_any(" orior_khw_machine_write end"));
}

void test_a_parts_writer_does_not_run_where_a_step_fails(void)
{
    static const char *const s_krs[1] = {"krs"};
    static const char *const s_steps[6] = {
        "tool:orior_krs_write", "tool:orior_khw_machine_write", "start", "read", "orior_krs_write", "end"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        write_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, written(s_krs, 1u));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
    write_set_up();
    static const char *const s_bad[1] = {"kdm"};
    TEST_ASSERT_EQUAL_INT(-1, written(s_bad, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

// the table of the case's tree: every file that a query of cu, sass and sm_86 needs
static void case_table_written(void)
{
    static const char *const s_files[8] = {"Lstar.klq", "cu.klm",    "cu.krs",    "sass.klm",
                                           "sass.krs",  "sm_86.khw", "sm_86.kqr", "sm_86.ksc"};
    table_written(s_tree, s_files, 8u);
}

// the query run with the words of `text`, split at each space: the code it answers
static int queried(const char *text)
{
    static char s_text[256];
    static const char *s_words[16];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_text, .src = text, .cap = EMBED_SIZEOF(s_text)});
    unsigned int count = 0u;
    for (char *at = s_text; (at[0] != '\0') && (count < 16u);)
    {
        s_words[count] = at;
        count += 1u;
        while ((at[0] != ' ') && (at[0] != '\0'))
        {
            at += 1;
        }
        if (at[0] == ' ')
        {
            at[0] = '\0';
            at += 1;
        }
    }
    s_err.at = 0ULL;
    return query_query_run(&(QueryLoopCfg){.context = &s_context, .words = s_words, .count = count, .err_msg = &s_err});
}

void test_a_query_writes_the_bridge_over_its_languages_then_puts_its_pairs_to_the_part(void)
{
    case_table_written();
    s_pairs_code = 6;
    TEST_ASSERT_EQUAL_INT(6, queried("--cu --sass --sm_86 --dry"));
    TEST_ASSERT_TRUE(called_any(" cu.krs sass.krs end pairs sm_86 sass dry"));
    write_set_up();
    case_table_written();
    TEST_ASSERT_EQUAL_INT(0, queried("--cu --sass"));
    TEST_ASSERT_FALSE(called_any("pairs"));
    write_set_up();
    case_table_written();
    s_code = 4LL;
    TEST_ASSERT_EQUAL_INT(4, queried("--cu --sass --sm_86"));
    TEST_ASSERT_FALSE(called_any("pairs"));
}

void test_a_query_whose_words_are_refused_writes_nothing(void)
{
    case_table_written();
    TEST_ASSERT_EQUAL_INT(-1, queried("--cu"));
    CLI_TEST_ASSERT_CONTAINS("query takes --<from> --<to>", why_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}
