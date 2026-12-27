// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_print_form.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/print_form.c
//
// The print is a stand-in that keeps what it gets. Thus no case writes a PDF or asks a printer
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/print/print.h"
#include "ui/cli/src/print/print_form.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_tree[PATH_MAX_LEN];
static char s_notice[ERR_MSG_MAX_LEN];
// what the print got, whether it works, and why it does not
static char s_path[PATH_MAX_LEN];
static char s_text[64];
static char s_goes[PATH_MAX_LEN];
static char s_pages[16];
static char s_paper[16];
static CliPrintTextOutCfg s_got;
static int s_works;
static const char *s_why;
// a print waits while this is 1. The count of the prints that came in, and of those that woke the view
static embed_atomic_u32 s_stays;
static embed_atomic_u32 s_came;
static embed_atomic_u32 s_wakes;

static void text_kept(char *out, unsigned long long capacity, const char *text, unsigned long long length)
{
    VerbaLinea line = {out, (embed_word)capacity, 0ULL};
    mmgr_line_put_n(&line, text, (embed_word)length);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    text_kept(s_notice, EMBED_SIZEOF(s_notice), args->text, CLI_UNITY_LENGTH(args->text));
}

static const char *root_given(void)
{
    return s_tree;
}

static int print_given(const CliPrintTextOutCfg *args)
{
    (void)EMBED_ATOMIC_ADD_32(&s_came, 1u);
    while (EMBED_ATOMIC_LOAD(&s_stays) != 0u)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    s_got = *args;
    text_kept(s_goes, EMBED_SIZEOF(s_goes), args->uri, CLI_UNITY_LENGTH(args->uri));
    text_kept(s_pages, EMBED_SIZEOF(s_pages), args->pages, CLI_UNITY_LENGTH(args->pages));
    text_kept(s_path, EMBED_SIZEOF(s_path), args->path, CLI_UNITY_LENGTH(args->path));
    text_kept(s_text, EMBED_SIZEOF(s_text), args->text, args->size);
    text_kept(s_paper, EMBED_SIZEOF(s_paper), args->paper, CLI_UNITY_LENGTH(args->paper));
    mmgr_line_put(args->err_msg, s_why);
    return s_works;
}

static void woke(void)
{
    (void)EMBED_ATOMIC_ADD_32(&s_wakes, 1u);
}

#define notice_post notice_given
#define command_line_root root_given
#define cli_print_document print_given
#include "ui/cli/src/print/print_form.c"
#undef notice_post
#undef command_line_root
#undef cli_print_document

// ---- the fixture ----

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

// the steps of the view until no print goes on, for 10 s at most
static void prints_ended(void)
{
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while (cli_print_form_waits() && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
        cli_print_form_step();
    }
    TEST_ASSERT_FALSE_MESSAGE(cli_print_form_waits(), "each print ends");
}

// the wait until `count` prints came in, for 10 s at most
static void prints_came(unsigned int count)
{
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while ((EMBED_ATOMIC_LOAD(&s_came) < count) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_EQUAL_UINT(count, EMBED_ATOMIC_LOAD(&s_came));
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    memor.set(&(MemoriaCfg){.dst = &s_form, .val = 0, .bytes = EMBED_SIZEOF(s_form)});
    s_form.paper = s_papers[0];
    s_offered[0] = '\0';
    (void)cli_view_commands_over_taken();
    cli_print_form_begin(woke);
    EMBED_ATOMIC_STORE(&s_stays, 0u);
    EMBED_ATOMIC_STORE(&s_came, 0u);
    EMBED_ATOMIC_STORE(&s_wakes, 0u);
    s_works = 1;
    s_why = "";
    s_notice[0] = '\0';
    s_path[0] = '\0';
    cli_unity_folder("build/print_tree", s_tree);
}

void tearDown(void)
{
    EMBED_ATOMIC_STORE(&s_stays, 0u);
    prints_ended();
    views_ended();
}

// the file `name` of the tree on display
static void displayed(const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, name, "one\n");
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, name, 20u, 80u, EMBED_NULL, &err_msg) >= 0, name);
}

// the command `name` run: what it gave, -1 where the module has no command of the name
static int ran(const char *name)
{
    int answer = -1;
    (void)cli_print_form_command(&(CliViewCommandsCfg){.name = name, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the PDF of the file `name` of the tree
static const char *pdf_of(const char *name)
{
    static char s_pdf[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = name, .joined = s_pdf);
    return s_pdf;
}

// ---- the cases ----

void test_print_opens_the_form_with_the_pdf_of_the_file(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere"));
    TEST_ASSERT_EQUAL_INT(0, ran("print"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("print.no-file"), s_notice);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_NONE, cli_view_commands_over_taken());
    displayed("a.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print"));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_OVER_PRINT, cli_view_commands_over_taken());
    TEST_ASSERT_EQUAL_STRING(pdf_of("a.c.pdf"), cli_print_form()->text[CLI_PRINT_FORM_PATH]);
    TEST_ASSERT_EQUAL_STRING("", s_path);
}

void test_print_here_prints_each_file_into_its_own_pdf(void)
{
    displayed("a.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_ended();
    TEST_ASSERT_EQUAL_STRING(pdf_of("a.c.pdf"), s_path);
    TEST_ASSERT_EQUAL_STRING(pdf_of("a.c.pdf"), s_notice);
    TEST_ASSERT_EQUAL_STRING("one\n", s_text);
    displayed("b.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_ended();
    TEST_ASSERT_EQUAL_STRING(pdf_of("b.c.pdf"), s_path);
    TEST_ASSERT_EQUAL_STRING(pdf_of("b.c.pdf"), s_notice);
}

void test_a_path_of_the_reader_stays_and_starts_at_the_tree(void)
{
    displayed("a.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print"));
    while (cli_print_form()->length[CLI_PRINT_FORM_PATH] != 0ULL)
    {
        cli_print_form_erased(CLI_PRINT_FORM_PATH);
    }
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_PATH, "own.pdf", 7ULL));
    displayed("b.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_ended();
    TEST_ASSERT_EQUAL_STRING(pdf_of("own.pdf"), s_path);
    TEST_ASSERT_EQUAL_STRING("own.pdf", s_notice);
}

void test_the_settings_go_to_the_print(void)
{
    displayed("a.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print"));
    cli_print_form_turned(CLI_PRINT_FORM_PAPER);
    cli_print_form_turned(CLI_PRINT_FORM_LANDSCAPE);
    cli_print_form_turned(CLI_PRINT_FORM_GRAY);
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_COPIES, "3", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_PAGES, "1-2", 3ULL));
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_URI, "ipp://a", 7ULL));
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_printed());
    prints_ended();
    TEST_ASSERT_EQUAL_STRING("letter", s_paper);
    TEST_ASSERT_TRUE(s_got.landscape && s_got.gray);
    TEST_ASSERT_EQUAL_UINT(3u, s_got.copies);
    TEST_ASSERT_EQUAL_STRING("1-2", s_pages);
    TEST_ASSERT_EQUAL_STRING("ipp://a", s_goes);
    TEST_ASSERT_EQUAL_STRING("ipp://a", s_notice);
    cli_print_form_turned(CLI_PRINT_FORM_PAPER);
    TEST_ASSERT_EQUAL_STRING("a4", cli_print_form()->paper);
    // a count that does not read is one copy
    cli_print_form_erased(CLI_PRINT_FORM_COPIES);
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_COPIES, "x", 1ULL));
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_printed());
    prints_ended();
    TEST_ASSERT_EQUAL_UINT(1u, s_got.copies);
}

void test_a_print_that_fails_says_why(void)
{
    TEST_ASSERT_EQUAL_INT(0, cli_print_form_printed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("printform.path-uri-empty"), s_notice);
    displayed("a.c");
    s_works = 0;
    s_why = "no printer";
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_ended();
    TEST_ASSERT_EQUAL_STRING("no printer", s_notice);
    s_why = "";
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_ended();
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.print-failed"), s_notice);
}

void test_a_print_goes_on_a_thread_with_the_text_and_the_settings_of_its_begin(void)
{
    displayed("a.c");
    EMBED_ATOMIC_STORE(&s_stays, 1u);
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_came(1u);
    // the printer does not answer yet, and the command and the step are back
    cli_print_form_step();
    TEST_ASSERT_TRUE(cli_print_form_waits());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_wakes));
    // the settings and the views change under the print
    cli_print_form_turned(CLI_PRINT_FORM_PAPER);
    views_ended();
    EMBED_ATOMIC_STORE(&s_stays, 0u);
    prints_ended();
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_wakes));
    TEST_ASSERT_EQUAL_STRING("one\n", s_text);
    TEST_ASSERT_EQUAL_STRING("a4", s_paper);
    TEST_ASSERT_EQUAL_STRING(pdf_of("a.c.pdf"), s_notice);
}

void test_prints_to_one_place_go_one_after_the_other_and_a_full_table_refuses(void)
{
    displayed("a.c");
    EMBED_ATOMIC_STORE(&s_stays, 1u);
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    // the print to another file does not wait for the two
    displayed("b.c");
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    prints_came(2u);
    TEST_ASSERT_TRUE(s_prints[0].begun && !s_prints[1].begun && s_prints[2].begun);
    TEST_ASSERT_EQUAL_INT(1, ran("print-here"));
    TEST_ASSERT_EQUAL_INT(0, ran("print-here"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.print-failed"), s_notice);
    EMBED_ATOMIC_STORE(&s_stays, 0u);
    prints_ended();
    TEST_ASSERT_EQUAL_UINT(4u, EMBED_ATOMIC_LOAD(&s_came));
}

void test_a_text_erases_by_the_character_and_refuses_what_does_not_fit(void)
{
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_PAGES, "1\xC3\xA9", 3ULL));
    cli_print_form_erased(CLI_PRINT_FORM_PAGES);
    TEST_ASSERT_EQUAL_STRING("1", cli_print_form()->text[CLI_PRINT_FORM_PAGES]);
    cli_print_form_erased(CLI_PRINT_FORM_PAGES);
    cli_print_form_erased(CLI_PRINT_FORM_PAGES);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_print_form()->length[CLI_PRINT_FORM_PAGES]);
    static char s_long[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = EMBED_SIZEOF(s_long)});
    TEST_ASSERT_EQUAL_INT(0, cli_print_form_typed(CLI_PRINT_FORM_PATH, s_long, PATH_MAX_LEN));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_EQUAL_STRING("", cli_print_form()->text[CLI_PRINT_FORM_PATH]);
    TEST_ASSERT_EQUAL_INT(1, cli_print_form_typed(CLI_PRINT_FORM_PATH, s_long, PATH_MAX_LEN - 1ULL));
    TEST_ASSERT_EQUAL_INT(0, cli_print_form_typed(CLI_PRINT_FORM_TEXTS, "a", 1ULL));
    cli_print_form_erased(CLI_PRINT_FORM_TEXTS);
}
