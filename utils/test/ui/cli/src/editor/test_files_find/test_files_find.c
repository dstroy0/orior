// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_find.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_find.c
//
// The runs of git are stand-ins. The one that asks for the tree's prefix gives the prefix that a case names. The
// search gives the exit code, output and errors that a case names, and records its words. The words that trust adds
// before git's own are a stand-in too. Thus the suite starts no process, and runs alike on each system
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/cli_internal_calls.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/machine/trust.h"
#include "ui/cli/src/text/patterns.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// What the prefix's run gives: whether it starts, and its output
static int s_prefix_starts;
static const char *s_prefix;
static unsigned long long s_prefix_size;
// What the search gives: whether it starts, its exit code, its output and its errors. Also its words, joined by spaces,
// and its folder
static int s_search_starts;
static long long s_code;
static const char *s_out;
static unsigned long long s_out_size;
static const char *s_err;
static char s_words_said[1024];
static char s_folder[64];

// `size` bytes of `text` in a cell of the runs' own, as the run stores what it reads
static char *run_cell(const char *text, unsigned long long size)
{
    char *const cell = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_runs_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = size});
    cell[size] = '\0';
    return cell;
}

static int run_given(const CliWordsCtx *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[1], .other = "rev-parse", .cap = CLI_POOL_BYTES}))
    {
        if (s_prefix_starts)
        {
            args->run_result->out = run_cell(s_prefix, s_prefix_size);
            args->run_result->out_size = s_prefix_size;
            args->run_result->code = 0LL;
        }
        return s_prefix_starts;
    }
    VerbaLinea line = {s_words_said, sizeof(s_words_said), 0ULL};
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_folder, .src = args->folder, .cap = sizeof(s_folder)});
    if (!s_search_starts)
    {
        return 0;
    }
    args->run_result->out = run_cell(s_out, s_out_size);
    args->run_result->out_size = s_out_size;
    args->run_result->err = run_cell(s_err, CLI_UNITY_LENGTH(s_err));
    args->run_result->err_size = CLI_UNITY_LENGTH(s_err);
    args->run_result->code = s_code;
    return 1;
}

static unsigned int git_words_given(const CliTrustTreeWordsCfg *args)
{
    args->words[0] = "-c";
    args->words[1] = "safe.directory=*";
    return 2u;
}

static const CliWordsNs s_test_words = {.run_result_free = cli_run_result_free, .run = run_given};
static const CliTrustTreeWordsNs s_test_trust = {.git_words = git_words_given};

#define cli_words_internal s_test_words
#define cli_trust_tree_words s_test_trust
#include "ui/cli/src/editor/files_find.c"
#undef cli_words_internal
#undef cli_trust_tree_words

// ---- the search ----

static CliPatterns s_patterns;
static CliPatterns s_set;
static CliWords s_specs;
static char s_written[1u << 16u];
static VerbaLinea s_out_line;
static char s_why[256];
static VerbaLinea s_err_msg;
// the hits passed to the case's own call, each `path:line:col:text` after a `|`, and how many
static char s_hits[1024];
static unsigned int s_hit_count;

static void hit_recorded(const CliEachHitCfg *args)
{
    s_hit_count += 1u;
    VerbaLinea line = {s_hits, sizeof(s_hits), CLI_UNITY_LENGTH(s_hits)};
    if (line.at + 256ULL >= sizeof(s_hits))
    {
        return;
    }
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, args->path);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line, args->line, 1u);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line, args->col, 1u);
    mmgr_line_ch(&line, ':');
    mmgr_line_put_n(&line, (const char *)args->text, args->size);
    (void)mmgr_line_finish(&line);
}

// git's answer to the search: its code, its output and its errors
static void git_says(long long code, const char *out, const char *err)
{
    s_search_starts = 1;
    s_code = code;
    s_out = out;
    s_out_size = CLI_UNITY_LENGTH(out);
    s_err = err;
}

static void prefix_is(const char *prefix)
{
    s_prefix_starts = 1;
    s_prefix = prefix;
    s_prefix_size = CLI_UNITY_LENGTH(prefix);
}

// the search of `query` as `how` reads it, written as JSON, or passed to the case's call where `each` is 1
static int searched(const char *query, CliSearching how, int each)
{
    return EMBED_CALL(cli_search_by_git, CliFilesRootCtx, .root = "/tree", .query = query, .how = how,
                      .specs = &s_specs, .patterns = &s_patterns, .set = &s_set, .out = each ? NULL : &s_out_line,
                      .err_msg = &s_err_msg, .each = each ? hit_recorded : NULL, .context = NULL);
}

static const char *written(void)
{
    (void)mmgr_line_finish(&s_out_line);
    return s_written;
}

static void patterns_read(CliPatterns *patterns, const char *text)
{
    EMBED_CALL(cli_patterns_text.read_set_text, CliPatternsTextCfg, .text = text, .size = CLI_UNITY_LENGTH(text),
               .patterns_out = patterns);
}

void setUp(void)
{
    cli_unity_begun();
    s_prefix_starts = 1;
    s_prefix = "\n";
    s_prefix_size = 1ULL;
    s_search_starts = 0;
    s_words_said[0] = '\0';
    s_folder[0] = '\0';
    s_patterns = (CliPatterns){0};
    s_set = (CliPatterns){0};
    s_specs = (CliWords){0};
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_specs,
               .word_text = ".");
    s_out_line = (VerbaLinea){s_written, sizeof(s_written), 0ULL};
    s_written[0] = '\0';
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    s_why[0] = '\0';
    s_hits[0] = '\0';
    s_hit_count = 0u;
}

void tearDown(void)
{
}

// ---- cli_search_by_git ----

void test_the_lines_git_finds_are_written_as_hits(void)
{
    git_says(0LL, "a.c:3:5:int x = 1;\nsub/b.c:10:1:  y  \n", "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("x", (CliSearching){0}, 0));
    TEST_ASSERT_EQUAL_STRING("[{\"path\":\"a.c\",\"line\":3,\"col\":5,\"text\":\"int x = 1;\"},{\"path\":\"sub/b.c\","
                             "\"line\":10,\"col\":1,\"text\":\"  y\"}]",
                             written());
    TEST_ASSERT_EQUAL_STRING(
        "git -c safe.directory=* grep -n --column -I --no-color --untracked --full-name -i -E -e x "
        "-- .",
        s_words_said);
    TEST_ASSERT_EQUAL_STRING("/tree", s_folder);
}

void test_a_search_by_case_and_whole_words_asks_git_for_them(void)
{
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_specs,
               .word_text = ":!gen");
    git_says(1LL, "", "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("Word", (CliSearching){.match_case = 1, .word_text = 1}, 0));
    TEST_ASSERT_EQUAL_STRING("[]", written());
    TEST_ASSERT_EQUAL_STRING("git -c safe.directory=* grep -n --column -I --no-color --untracked --full-name -w -E -e "
                             "Word -- . :!gen",
                             s_words_said);
}

void test_a_path_under_the_prefix_loses_it(void)
{
    prefix_is("sub/\n");
    git_says(0LL, "sub/b.c:1:1:one\na:2:1:two\nzzzz/c.c:3:1:three\n", "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("o", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_STRING("|b.c:1:1:one|a:2:1:two|zzzz/c.c:3:1:three", s_hits);
}

void test_no_prefix_where_git_gives_none_or_one_too_long(void)
{
    s_prefix_starts = 0;
    git_says(0LL, "sub/b.c:1:1:one\n", "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("o", (CliSearching){0}, 1));
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN + 4u; at += 1u)
    {
        s_long[at] = 's';
    }
    s_long[CLI_PATH_MAX_LEN + 4u] = '\0';
    prefix_is(s_long);
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("o", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_STRING("|sub/b.c:1:1:one|sub/b.c:1:1:one", s_hits);
}

void test_a_line_with_no_whole_line_or_column_is_passed_over(void)
{
    git_says(0LL,
             "nocolon\na.c:1\na.c:x:1:t\na.c:1::t\na.c:+:1:t\na.c:99999999999999999999:1:t\na.c:+2:+3:kept\n"
             "a.c:4:5\n",
             "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("t", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_STRING("|a.c:2:3:kept|a.c:4:5:", s_hits);
}

void test_a_path_too_long_to_hold_is_passed_over(void)
{
    static char s_lines[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {s_lines, sizeof(s_lines), 0ULL};
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'p');
    }
    mmgr_line_put(&line, ":1:1:long\nok.c:2:1:short\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    git_says(0LL, s_lines, "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("o", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_STRING("|ok.c:2:1:short", s_hits);
}

void test_a_file_that_the_patterns_or_the_set_hide_is_passed_over(void)
{
    patterns_read(&s_patterns, "!*.log");
    patterns_read(&s_set, "!gen/**");
    git_says(0LL, "run.log:1:1:a\ngen/x.c:1:1:b\nsrc/y.c:1:1:c\n", "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("a|b|c", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_STRING("|src/y.c:1:1:c", s_hits);
}

void test_the_hits_stop_at_their_max(void)
{
    static char s_many[(CLI_HITS_MAX + 2u) * 16u];
    VerbaLinea line = {s_many, sizeof(s_many), 0ULL};
    for (unsigned int at = 0u; at < CLI_HITS_MAX + 1u; at += 1u)
    {
        mmgr_line_put(&line, "f.c:");
        mmgr_line_decimal(&line, at + 1u, 1u);
        mmgr_line_put(&line, ":1:x\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    git_says(0LL, s_many, "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("x", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_UINT(CLI_HITS_MAX, s_hit_count);
}

void test_no_match_passed_to_a_call_writes_nothing(void)
{
    git_says(1LL, "", "");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FOUND, searched("x", (CliSearching){0}, 1));
    TEST_ASSERT_EQUAL_UINT(0u, s_hit_count);
    TEST_ASSERT_EQUAL_STRING("", written());
}

void test_a_regular_expression_git_refuses_says_why(void)
{
    git_says(128LL, "", "\n  fatal: command line, '(': Unmatched ( or \\(: regular expression \n");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_FAILED, searched("(", (CliSearching){0}, 0));
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_EQUAL_STRING("fatal: command line, '(': Unmatched ( or \\(: regular expression", s_why);
}

void test_git_that_fails_otherwise_or_does_not_start_finds_nothing(void)
{
    git_says(128LL, "", "fatal: not a git repository");
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_NONE, searched("x", (CliSearching){0}, 0));
    s_search_starts = 0;
    TEST_ASSERT_EQUAL_INT(CLI_GIT_SEARCH_NONE, searched("x", (CliSearching){0}, 0));
    TEST_ASSERT_EQUAL_STRING("", written());
}
