// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tables_pull.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/tables_pull.c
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
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

static void tables_set_up(void);

// the reading `text`'s words request: 1 with its mode into `mode`, 0 for a pull, -1 refused
static int read_state_of(const char *text, const char **mode)
{
    static char s_text[256];
    static const char *s_words[16];
    char why[512];
    memor.cpy(&(MemoriaCfg){.dst = s_text, .src = text, .bytes = CLI_UNITY_LENGTH(text) + 1u});
    unsigned int count = 0u;
    for (char *at = s_text; (at[0] != '\0') && (count < 16u);)
    {
        while (at[0] == ' ')
        {
            at[0] = '\0';
            at += 1;
        }
        if (at[0] == '\0')
        {
            break;
        }
        s_words[count] = at;
        count += 1u;
        while ((at[0] != ' ') && (at[0] != '\0'))
        {
            at += 1;
        }
    }
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    *mode = EMBED_NULL;
    return EMBED_CALL(query_loops_err_msg_words_count_mode.read_state, QueryLoopsErrMsgWordsCountModeCfg,
                      .words = s_words, .count = count, .mode = mode, .err_msg = &err_msg);
}

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    tables_set_up();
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
    cli_unity_pool_emptied();
}

void test_architectures_alone_or_nothing_request_a_pull(void)
{
    const char *mode = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, read_state_of("sm_86 sm_90", &mode));
    TEST_ASSERT_EQUAL_INT(0, read_state_of("", &mode));
}

void test_the_fields_of_a_table_are_a_read_state_of_one_architecture(void)
{
    const char *mode = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(1, read_state_of("fields sm_86", &mode));
    TEST_ASSERT_EQUAL_STRING("spans", mode);
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("fields sm_86 extra", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("fields", &mode));
}

void test_a_read_state_of_encodings_is_of_two_words_and_a_banks_size(void)
{
    const char *mode = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(1, read_state_of("read sm_86 --bank 0x174 0000460000047ab9 000fc80000000a00", &mode));
    TEST_ASSERT_EQUAL_STRING("class", mode);
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 0000460000047ab9", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 --bank", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 a b c", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 --bank 0x174", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read sm_86 --bank 0x174 a b c", &mode));
    TEST_ASSERT_EQUAL_INT(-1, read_state_of("read", &mode));
}

// ---- the tables' run ----
//
// Stand-ins take the programs of the tables, the run and the printer. Each stand-in is a step by a name, and the step
// named in s_refused fails. The folders of the case's tree, its paths and its words stay the tree's own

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

// The step that fails, EMBED_NULL for none. Then the architectures that the words want and their count. Then the exit
// code of the capture and of the reader, and the architecture whose capture the funnel finds no tables in
static const char *s_refused;
static const char *const *s_arches;
// the architecture that a case wants where it names none
static const char *const s_one_arch[1] = {"sm_86"};
static unsigned int s_arch_count;
static long long s_capture_code;
static long long s_read_code;
static const char *s_empty;
// the words of each capture's run, a line each, and the count of runs
static char s_captures[2][16384];
static unsigned int s_capture_count;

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

static unsigned int architectures_given(const QueryTablesErrMsgCtx *args)
{
    called("architectures");
    for (unsigned int at = 0u; at < s_arch_count; at += 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->arches[at], .src = s_arches[at], .cap = 16u});
    }
    if (s_arch_count == 0u)
    {
        mmgr_line_put(args->err_msg, "no architectures");
    }
    return s_arch_count;
}

// the disassembler, under the tables' folder as the tree's own is
static int disassembler_given(const QueryTablesOutErrMsgCtx *args)
{
    VerbaLinea line = {args->program, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->out);
    mmgr_line_put(&line, "/nvdisasm");
    (void)mmgr_line_finish(&line);
    return !refused("disassembler", args->err_msg);
}

// the key cubin of an architecture, under the tree where the architecture is the step that fails
static int key_cubin_given(const QueryTablesOutArchCtx *args)
{
    VerbaLinea line = {args->cubin, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->out);
    mmgr_line_put(&line, "/cubins/");
    mmgr_line_put(&line, args->arch);
    (void)mmgr_line_finish(&line);
    return !refused(args->arch, args->err_msg);
}

static int docker_given(const QueryTablesPathCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "docker", .cap = QUERY_PATH_MAX_LEN});
    return !refused("docker", args->err_msg);
}

// the step of a tool is "tool:" and its name, apart from the run of the same name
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
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

static void print_given(const QueryTextCtx *args)
{
    called(args->text);
}

// whether the text `text` names `word`
static int names(const char *text, const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = text, .cap = POOL_BYTES, .other = word, .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    const int fails = refused(args->name, args->err_msg);
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "tables_capture", .cap = 64u}) &&
        (s_capture_count < 2u))
    {
        VerbaLinea line = {s_captures[s_capture_count], EMBED_SIZEOF(s_captures[0]), 0ULL};
        for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
        {
            mmgr_line_put(&line, (at == 0u) ? "" : " ");
            mmgr_line_put(&line, args->words[at]);
        }
        (void)mmgr_line_finish(&line);
        s_capture_count += 1u;
    }
    const int funnel = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "orior_tables_funnel", .cap = 64u});
    const int reader = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "orior_tables_read", .cap = 64u});
    const int empty = funnel && (s_empty != EMBED_NULL) && names(args->words[1], s_empty);
    *args->code = funnel ? (empty ? 3LL : 0LL) : (reader ? s_read_code : s_capture_code);
    if (reader)
    {
        // the reader's words after its program and the table: its mode, then the words that follow the architecture
        for (unsigned int at = 2u; args->words[at] != EMBED_NULL; at += 1u)
        {
            called(args->words[at]);
        }
    }
    return !fails;
}

static const QueryTablesErrMsgNs s_test_architectures = {.architectures = architectures_given};
static const QueryTablesOutErrMsgNs s_test_disassembler = {.disassembler = disassembler_given};
static const QueryTablesOutArchNs s_test_key_cubin = {.key_cubin = key_cubin_given};
static const QueryTablesPathNs s_test_docker = {.program = docker_given};
static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryTextNsTable s_test_print = {.print = print_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};

// the source compiled here, with the test's steps
#define query_tables_err_msg_internal s_test_architectures
#define query_tables_out_err_msg_internal s_test_disassembler
#define query_tables_out_arch_internal s_test_key_cubin
#define query_tables_path_internal s_test_docker
#define query_loops_err_msg_context s_test_tools
#define query_loops_context_run s_test_run
#define query_text_internal s_test_print
#define query_loops_context_err_msg_name_run s_test_runs
#include "includes/compute/learn/tables_pull.c"
#undef query_tables_err_msg_internal
#undef query_tables_out_err_msg_internal
#undef query_tables_out_arch_internal
#undef query_tables_path_internal
#undef query_loops_err_msg_context
#undef query_loops_context_run
#undef query_text_internal
#undef query_loops_context_err_msg_name_run

// the tree of the case, its context, and why a call failed
static char s_case_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void tables_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_arches = s_one_arch;
    s_arch_count = 1u;
    s_capture_code = 0LL;
    s_read_code = 0LL;
    s_empty = EMBED_NULL;
    s_captures[0][0] = '\0';
    s_captures[1][0] = '\0';
    s_capture_count = 0u;
    cli_unity_folder("tables_pull", s_case_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_case_root;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// the file `name` under the tables' folder of the case's tree, written
static void table_written(const char *name)
{
    char folder[QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put(&line, s_case_root);
    mmgr_line_put(&line, "/" QUERY_TABLES_OUT "/tables");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    line = (VerbaLinea){path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "table", .size = 5ULL));
}

// the tables run with the words of `text`, split at each space: the code that it answers
static int tables(const char *text)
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
    return query_tables_run(
        &(QueryLoopCfg){.context = &s_context, .words = s_words, .count = count, .err_msg = &s_err});
}

void test_words_the_tables_refuse_start_no_run(void)
{
    TEST_ASSERT_EQUAL_INT(-1, tables("fields"));
    TEST_ASSERT_EQUAL_STRING("tables fields takes the architecture, sm_86, first", why_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_refused = "start";
    TEST_ASSERT_EQUAL_INT(-1, tables(""));
    TEST_ASSERT_EQUAL_STRING("no start", why_read());
    TEST_ASSERT_FALSE(called_any("architectures"));
}

void test_a_pull_that_wants_no_architecture_ends_its_run_and_says_why(void)
{
    s_arch_count = 0u;
    TEST_ASSERT_EQUAL_INT(-1, tables(""));
    TEST_ASSERT_EQUAL_STRING("no architectures", why_read());
    TEST_ASSERT_TRUE(called_any(" architectures no architectures end"));
}

void test_a_pull_where_every_architecture_has_its_tables_writes_nothing(void)
{
    s_arches = (const char *const[]){"sm_86", "sm_90"};
    s_arch_count = 2u;
    table_written("sm_86_instructions.txt");
    table_written("sm_86_latencies.txt");
    table_written("sm_90_instructions.txt");
    table_written("sm_90_latencies.txt");
    TEST_ASSERT_EQUAL_INT(0, tables("sm_86 sm_90"));
    TEST_ASSERT_TRUE(called_any("  sm_86: its tables are   sm_90: its tables are tables: every one of 2 architectures "
                                "is under "));
    TEST_ASSERT_FALSE(called_any("disassembler"));
}

void test_a_pull_captures_and_funnels_each_architecture_that_lacks_a_table(void)
{
    // sm_86 lacks its latencies alone, and sm_90 has both
    s_arches = (const char *const[]){"sm_86", "sm_90", "sm_75"};
    s_arch_count = 3u;
    table_written("sm_86_instructions.txt");
    table_written("sm_90_instructions.txt");
    table_written("sm_90_latencies.txt");
    s_empty = "sm_75.capture";
    TEST_ASSERT_EQUAL_INT(1, tables(""));
    TEST_ASSERT_TRUE(called_any(" disassembler sm_86 sm_75 docker   the disassembler run over 2 key cubins in "
                                "orior-test-system-ubuntu:latest tables_capture tool:orior_tables_funnel"));
    TEST_ASSERT_TRUE(called_any("  sm_86: its tables written"));
    TEST_ASSERT_TRUE(called_any("  sm_75: the funnel found no tables in its capture, exit 3"));
    TEST_ASSERT_TRUE(called_any("tables: 1 of 2 architectures written under "));
    TEST_ASSERT_EQUAL_UINT(1u, s_capture_count);
    // the container's words: the tree mounted at /tree, the script and its words inside it, then the cubins
    TEST_ASSERT_TRUE(names(s_captures[0], "docker run --rm -v "));
    TEST_ASSERT_TRUE(names(s_captures[0],
                           ":/tree orior-test-system-ubuntu:latest sh /tree/" QUERY_TABLES_SOURCE
                           "/tables_capture.sh /tree/" QUERY_TABLES_OUT "/nvdisasm /tree/" QUERY_TABLES_OUT
                           "/captures /tree/" QUERY_TABLES_SOURCE "/tables_intercept.c -I/tree/deps/mmgr/include"));
    TEST_ASSERT_TRUE(names(s_captures[0], " -DMMGR_ENABLE_DMA=0 "));
    TEST_ASSERT_TRUE(names(s_captures[0], " /tree/deps/mmgr/src/clz/*.c "));
    TEST_ASSERT_TRUE(
        names(s_captures[0], " -- /tree/" QUERY_TABLES_OUT "/cubins/sm_86 /tree/" QUERY_TABLES_OUT "/cubins/sm_75"));
}

void test_a_pull_that_writes_every_table_answers_zero(void)
{
    TEST_ASSERT_EQUAL_INT(0, tables("sm_86"));
    TEST_ASSERT_TRUE(called_any("tables: 1 of 1 architectures written under "));
    TEST_ASSERT_TRUE(called_any(" end"));
}

void test_a_pull_of_more_cubins_than_one_run_holds_runs_the_container_again(void)
{
    static char s_names[40][16];
    static const char *s_list[40];
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        VerbaLinea line = {s_names[at], EMBED_SIZEOF(s_names[0]), 0ULL};
        mmgr_line_put(&line, "sm_");
        mmgr_line_decimal(&line, 10ULL + at, 0u);
        (void)mmgr_line_finish(&line);
        s_list[at] = s_names[at];
    }
    s_arches = s_list;
    s_arch_count = 40u;
    TEST_ASSERT_EQUAL_INT(0, tables(""));
    TEST_ASSERT_EQUAL_UINT(2u, s_capture_count);
    // the second run holds the cubins that the first had no room for, and the first run's no more
    TEST_ASSERT_FALSE(names(s_captures[1], "/cubins/sm_10 "));
    TEST_ASSERT_TRUE(names(s_captures[1], "/cubins/sm_49"));
    TEST_ASSERT_TRUE(names(s_captures[0], "/cubins/sm_10 "));
    TEST_ASSERT_FALSE(names(s_captures[0], "/cubins/sm_49"));
    TEST_ASSERT_TRUE(called_any("tables: 40 of 40 architectures written under "));
}

void test_a_pull_stops_where_a_step_of_its_capture_fails(void)
{
    static const char *const s_steps[6] = {
        "disassembler", "sm_86", "docker", "tables_capture", "tool:orior_tables_funnel", "orior_tables_funnel"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        tables_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, tables(""));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
        TEST_ASSERT_TRUE(called_any(" end"));
    }
}

void test_a_capture_that_does_not_end_clean_funnels_nothing(void)
{
    s_capture_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, tables(""));
    TEST_ASSERT_EQUAL_STRING("the capture in orior-test-system-ubuntu:latest did not end clean", why_read());
    TEST_ASSERT_FALSE(called_any("funnel"));
}

void test_a_pull_whose_tables_folder_is_not_made_funnels_nothing(void)
{
    // a file where the tables' folder goes
    char out[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&line, s_case_root);
    mmgr_line_put(&line, "/" QUERY_TABLES_OUT);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out));
    mmgr_line_put(&line, "/tables");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = out,
                                .bytes = "file", .size = 4ULL));
    TEST_ASSERT_EQUAL_INT(-1, tables(""));
    TEST_ASSERT_TRUE(called_any("tool:orior_tables_funnel end"));
    TEST_ASSERT_EQUAL_STRING("", why_read());
}

void test_a_read_or_its_fields_run_the_reader_over_the_architectures_table(void)
{
    table_written("sm_86_instructions.txt");
    s_read_code = 4LL;
    TEST_ASSERT_EQUAL_INT(4, tables("read sm_86 --bank 0x174 0000460000047ab9 000fc80000000a00"));
    TEST_ASSERT_TRUE(called_any(" tool:orior_tables_read orior_tables_read class --bank 0x174 0000460000047ab9 "
                                "000fc80000000a00 end"));
    tables_set_up();
    table_written("sm_86_instructions.txt");
    TEST_ASSERT_EQUAL_INT(0, tables("fields sm_86"));
    TEST_ASSERT_TRUE(called_any(" orior_tables_read spans end"));
}

void test_a_read_with_no_table_or_reader_says_why(void)
{
    TEST_ASSERT_EQUAL_INT(-1, tables("fields sm_86"));
    TEST_ASSERT_EQUAL_STRING("no table for sm_86: run imp protocol tables sm_86 first", why_read());
    TEST_ASSERT_TRUE(called_any(" no table for sm_86: run imp protocol tables sm_86 first end"));
    TEST_ASSERT_FALSE(called_any("tool:"));
    tables_set_up();
    table_written("sm_86_instructions.txt");
    s_refused = "tool:orior_tables_read";
    TEST_ASSERT_EQUAL_INT(-1, tables("fields sm_86"));
    TEST_ASSERT_EQUAL_STRING("no tool:orior_tables_read", why_read());
    tables_set_up();
    table_written("sm_86_instructions.txt");
    s_refused = "orior_tables_read";
    TEST_ASSERT_EQUAL_INT(-1, tables("fields sm_86"));
    TEST_ASSERT_EQUAL_STRING("no orior_tables_read", why_read());
}

void test_a_reader_that_answers_below_zero_with_no_why_prints_nothing(void)
{
    table_written("sm_86_instructions.txt");
    s_read_code = -2LL;
    TEST_ASSERT_EQUAL_INT(-2, tables("fields sm_86"));
    TEST_ASSERT_TRUE(called_any(" spans end"));
    TEST_ASSERT_EQUAL_STRING("", why_read());
}

void test_a_run_that_does_not_end_answers_minus_one(void)
{
    s_refused = "end";
    TEST_ASSERT_EQUAL_INT(-1, tables("sm_86"));
    TEST_ASSERT_EQUAL_STRING("no end", why_read());
}
