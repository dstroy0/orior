// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_decode.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/decode.c
//
// Stand-ins take the decoder's tool, its run, the run's writer and the printer. Each stand-in is a step by a name, and
// the step named in s_refused fails
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the steps taken, each a word after a space
static char s_calls[8192];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// The step that fails, EMBED_NULL for none. Then the decoder's exit code and the text that it passed the run,
// EMBED_NULL for none
static const char *s_refused;
static long long s_code;
static const char *s_displayed;
// the words that the decoder ran with and their count
static char s_words_ran[4096];
static unsigned int s_word_count;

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

static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = "kdecode", .cap = QUERY_PATH_MAX_LEN});
    return !refused("tool", args->err_msg);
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

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    VerbaLinea line = {s_words_ran, EMBED_SIZEOF(s_words_ran), 0ULL};
    s_word_count = 0u;
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_put(&line, (at == 0u) ? "" : " ");
        mmgr_line_put(&line, args->words[at]);
        s_word_count += 1u;
    }
    (void)mmgr_line_finish(&line);
    *args->code = s_code;
    return !refused("run", args->err_msg);
}

// the decoder's text, in a cell of the pool as the run's writer gives it
static char *read_alloc_given(const QueryCountNameCtx *args)
{
    called(args->name);
    if (s_displayed == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_displayed);
    char *const cell = g_platform_guard->persistent_buf_alloc(size + 1u, g_query_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_displayed, .bytes = (embed_word)size + 1u});
    *args->size_pointer = size;
    return cell;
}

static void print_given(const QueryTextCtx *args)
{
    called("|");
    called(args->text);
}

static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_run = ran};
static const QueryCountNameNs s_test_writer = {.writer_read_alloc = read_alloc_given};
static const QueryTextNsTable s_test_print = {.print = print_given};

// the source compiled here, with the test's steps
#define query_loops_err_msg_context s_test_tools
#define query_loops_context_run s_test_run
#define query_loops_context_err_msg_name_run s_test_runs
#define query_count_name_internal s_test_writer
#define query_text_internal s_test_print
#include "includes/compute/learn/decode.c"
#undef query_loops_err_msg_context
#undef query_loops_context_run
#undef query_loops_context_err_msg_name_run
#undef query_count_name_internal
#undef query_text_internal

// the case's context, and why a call failed
static QueryContext s_context;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

void setUp(void)
{
    cli_unity_begun();
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_code = 0LL;
    s_displayed = EMBED_NULL;
    s_words_ran[0] = '\0';
    s_word_count = 0u;
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// the decode run with `count` `words`: the code it answers
static int decoded(const char *const *words, unsigned int count)
{
    s_err.at = 0ULL;
    return query_decode_run(&(QueryLoopCfg){.context = &s_context, .words = words, .count = count, .err_msg = &s_err});
}

void test_the_decoder_runs_with_its_words_and_each_line_it_passed_is_printed(void)
{
    static const char *const s_words[3] = {"--table", "rows", "run.qry"};
    s_displayed = "first\r\n\nsecond\nlast";
    s_code = 5LL;
    TEST_ASSERT_EQUAL_INT(5, decoded(s_words, 3u));
    TEST_ASSERT_EQUAL_STRING("kdecode --table rows run.qry", s_words_ran);
    // the print leaves out a line's \r, and an empty line prints nothing
    TEST_ASSERT_EQUAL_STRING(" tool build/engine/kdecode/qry start run orior_kdecode | first | second | last end",
                             s_calls);
}

void test_a_decoder_that_passed_nothing_prints_nothing(void)
{
    static const char *const s_words[1] = {"--blob"};
    TEST_ASSERT_EQUAL_INT(0, decoded(s_words, 1u));
    TEST_ASSERT_EQUAL_STRING(" tool build/engine/kdecode/qry start run orior_kdecode end", s_calls);
}

void test_a_line_past_its_room_is_not_printed(void)
{
    static char s_long[QUERY_LINE_MAX_LEN + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    static const char *const s_words[1] = {"--blob"};
    s_displayed = s_long;
    TEST_ASSERT_EQUAL_INT(0, decoded(s_words, 1u));
    TEST_ASSERT_EQUAL_STRING(" tool build/engine/kdecode/qry start run orior_kdecode end", s_calls);
}

void test_the_decoder_takes_its_room_of_words_and_drops_the_rest(void)
{
    static const char *s_many[QUERY_WORDS_MAX + 3u];
    for (unsigned int at = 0u; at < (QUERY_WORDS_MAX + 3u); at += 1u)
    {
        s_many[at] = "w";
    }
    TEST_ASSERT_EQUAL_INT(0, decoded(s_many, QUERY_WORDS_MAX + 3u));
    TEST_ASSERT_EQUAL_UINT(QUERY_WORDS_MAX + 1u, s_word_count);
}

void test_the_decode_takes_words_and_stops_where_a_step_fails(void)
{
    TEST_ASSERT_EQUAL_INT(-1, decoded(EMBED_NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS("decode takes the decoder's words", why_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    static const char *const s_words[1] = {"--blob"};
    static const char *const s_steps[4] = {"tool", "start", "run", "end"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        setUp();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, decoded(s_words, 1u));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
}
