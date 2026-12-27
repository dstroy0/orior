// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_report_file.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/report_file.c
#include "includes/base/job_ring/job_ring.h"
#include "includes/program/machine/net.h"
#include "includes/program/machine/report_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// What the test's GitHub CLI answers: whether it starts, holds a sign-in, and what its list of issues writes. Also
// whether it makes an issue with the labels and without them, and what it writes for the issue it makes
static int s_gh_starts;
static int s_signed_in;
static int s_list_works;
static const char *s_listed;
static int s_labelled_made;
static int s_plain_made;
static const char *s_created;
// the requests of the GitHub CLI, each a line of its words, and the input of the last
static char s_requests_text[4096];
static VerbaLinea s_requests = {s_requests_text, EMBED_SIZEOF(s_requests_text), 0ULL};
static char s_input[256];
// whether the reporter reaches GitHub, files errors on its own, and has the network off
static int s_reaches;
static int s_auto;
static int s_net_off;
// whether the reader's opener starts, and the words of the last start
static int s_opener_starts;
static char s_opened[1024];
// the temporary cells of the machine owner that the test's guard grants before it refuses one, ~0u for all
static unsigned int s_grants;

// the run's result of the test's GitHub CLI, and its output
static RunResult s_run;
static char s_run_out[1024];

static RunResult *run_result_given(void)
{
    return &s_run;
}

static int feed_given(const WordsCtx *args)
{
    unsigned int count = 0u;
    while (args->words[count] != EMBED_NULL)
    {
        mmgr_line_put(&s_requests, (count != 0u) ? " " : "");
        mmgr_line_put(&s_requests, args->words[count]);
        count += 1u;
    }
    mmgr_line_put(&s_requests, "\n");
    (void)mmgr_line_finish(&s_requests);
    VerbaLinea input = {s_input, EMBED_SIZEOF(s_input), 0ULL};
    mmgr_line_put_n(&input, (args->input != EMBED_NULL) ? args->input : "", args->length);
    (void)mmgr_line_finish(&input);
    const char *out = "";
    int well = 1;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[1], .other = "auth", .cap = POOL_BYTES}))
    {
        well = s_signed_in;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[2], .other = "list", .cap = POOL_BYTES}))
    {
        well = s_list_works;
        out = s_listed;
    }
    else
    {
        well = (count == 13u) ? s_labelled_made : s_plain_made;
        out = s_created;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(out);
    memor.cpy(&(MemoriaCfg){.dst = s_run_out, .src = out, .bytes = size + 1u});
    s_run.out = s_run_out;
    s_run.out_size = size;
    s_run.code = well ? 0LL : 1LL;
    return s_gh_starts;
}

static void free_given(const WordsCtx *args)
{
    (void)args;
}

static int started_given(const WordsIdCtx *args)
{
    VerbaLinea opened = {s_opened, EMBED_SIZEOF(s_opened), 0ULL};
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_put(&opened, (at != 0u) ? " " : "");
        mmgr_line_put(&opened, args->words[at]);
    }
    (void)mmgr_line_finish(&opened);
    return s_opener_starts;
}

static int reach_given(const NetAddressCfg *args)
{
    (void)args;
    return s_reaches;
}

static int report_auto_given(void)
{
    return s_auto;
}

static int net_off_given(void)
{
    return s_net_off;
}

// the guard of the pool and the facts of the system as the tree gives them, read before the test's take their names
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

static const SystemFacts *facts_given(void)
{
    return system_facts();
}

// The test's guard: the pool's, which refuses a temporary cell of the machine owner once s_grants runs out
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
// the test's facts of the system, whose opener a case sets
static SystemFacts s_test_facts;

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    if ((owner == g_machine_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return EMBED_NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

// The capacity of the body that the test's writer fills as it writes, 0 for none. Also the texts put that the
// test's writer counts, and the one after which it fills its line, 0 for none
static unsigned long long s_fill_capacity;
static unsigned int s_puts;
static unsigned int s_fill_put;

// `text` put after `line` as the tree puts it, the line filled after the put that the case names
static embed_word line_put_given(VerbaLinea *line, const char *text)
{
    const embed_word put = mmgr_line_put(line, text);
    s_puts += 1u;
    if (s_puts == s_fill_put)
    {
        line->at = line->capacity;
    }
    return put;
}

// a report's body written as the tree writes it, its line filled where its capacity is s_fill_capacity
static void body_given(const MachineReportCtx *args)
{
    report_internal.body(args);
    if (args->out->capacity == s_fill_capacity)
    {
        args->out->at = args->out->capacity;
    }
}

static ReportNs s_test_report;
static WordsNs s_test_words;
static const WordsIdNs s_test_started = {.started_outside = started_given};
static NetAddressNs s_test_net;

// the source compiled here, with the test's GitHub CLI, opener, network, facts of the system and guard
#define run_result_alloc run_result_given
#define words_internal s_test_words
#define words_id_internal s_test_started
#define net_address s_test_net
#define report_auto report_auto_given
#define net_is_disable net_off_given
#define system_facts() (&s_test_facts)
#define g_platform_guard s_test_guard
#define mmgr_line_put line_put_given
#define report_internal s_test_report
#include "includes/program/machine/report_file.c"
#undef mmgr_line_put
#undef report_internal
#undef run_result_alloc
#undef words_internal
#undef words_id_internal
#undef net_address
#undef report_auto
#undef net_is_disable
#undef system_facts
#undef g_platform_guard

// the folder of a case's tree, what a case filed and how, and why a page did not open
static char s_dir[PATH_MAX_LEN];
static Filed s_filed_out;
static char s_why_text[1024];
static VerbaLinea s_why = {s_why_text, EMBED_SIZEOF(s_why_text), 0ULL};

#define TEST_HOME "https://github.com/" REPORT_REPOSITORY

// the report of a crash filed
static void report_filed(void)
{
    static const Report s_report = {"cli", "it fell over", "ran it", "1. run", "a log line", "a_program"};
    report_file(&(ReportRootCfg){.root = s_dir, .report = &s_report, .filed = &s_filed_out});
}

// the error `message` of the category "build" filed on its own: 1 where it filed it
static int error_filed(const char *message)
{
    return report_error(&(ReportCategoryCfg){.category = "build",
                                             .root = s_dir,
                                             .filed = &s_filed_out,
                                             .message = message,
                                             .detail = "the detail",
                                             .program = "a_program"});
}

// the page `url` opened, why not in s_why_text: 1 where it opened
static int page_opened(const char *url)
{
    s_why.at = 0ULL;
    const int opened = report_open_page(&(ReportErrMsgCfg){.err_msg = &s_why, .url = url});
    (void)mmgr_line_finish(&s_why);
    return opened;
}

void setUp(void)
{
    cli_unity_begun();
    s_gh_starts = 1;
    s_signed_in = 1;
    s_list_works = 1;
    s_listed = "";
    s_labelled_made = 1;
    s_plain_made = 1;
    s_created = "Creating issue\n" TEST_HOME "/issues/9\n";
    s_requests.at = 0ULL;
    s_requests_text[0] = '\0';
    s_input[0] = '\0';
    s_reaches = 1;
    s_auto = 1;
    s_net_off = 0;
    s_opener_starts = 1;
    s_opened[0] = '\0';
    s_grants = ~0u;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    s_test_facts = *facts_given();
    s_test_facts.opener = "xdg-open";
    s_test_facts.opener_word = EMBED_NULL;
    s_test_words = words_internal;
    s_test_words.run_result_feed = feed_given;
    s_test_words.run_result_free = free_given;
    s_fill_capacity = 0ULL;
    s_puts = 0u;
    s_fill_put = 0u;
    s_test_report = report_internal;
    s_test_report.body = body_given;
    s_test_net = net_address;
    s_test_net.reach = reach_given;
    s_filed_count = 0u;
    memor.set(&(MemoriaCfg){.dst = &s_filed_out, .val = 0, .bytes = EMBED_SIZEOF(s_filed_out)});
    s_why_text[0] = '\0';
    cli_unity_folder("report_file", s_dir);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_only_a_page_of_the_repository_opens(void)
{
    TEST_ASSERT_EQUAL_INT(1, page_opened(TEST_HOME));
    TEST_ASSERT_EQUAL_STRING("xdg-open " TEST_HOME, s_opened);
    TEST_ASSERT_EQUAL_INT(1, page_opened(TEST_HOME "/issues/new?title=x"));
    TEST_ASSERT_EQUAL_INT(0, page_opened(TEST_HOME "x"));
    CLI_TEST_ASSERT_CONTAINS(REPORT_REPOSITORY, s_why_text);
    TEST_ASSERT_EQUAL_INT(0, page_opened("https://example.com/"));
    TEST_ASSERT_NOT_EQUAL(0ULL, s_why.at);
}

void test_an_opener_with_a_word_takes_it_before_the_address_and_one_that_does_not_start_says_so(void)
{
    s_test_facts.opener = "cmd";
    s_test_facts.opener_word = "/c";
    TEST_ASSERT_EQUAL_INT(1, page_opened(TEST_HOME));
    TEST_ASSERT_EQUAL_STRING("cmd /c " TEST_HOME, s_opened);
    s_opener_starts = 0;
    TEST_ASSERT_EQUAL_INT(0, page_opened(TEST_HOME));
    CLI_TEST_ASSERT_CONTAINS("cmd", s_why_text);
}

void test_a_report_whose_error_is_an_open_issue_files_as_nothing(void)
{
    s_listed = "  " TEST_HOME "/issues/7\n";
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_KNOWN, s_filed_out.type);
    TEST_ASSERT_EQUAL_STRING(TEST_HOME "/issues/7", s_filed_out.url);
    CLI_TEST_ASSERT_CONTAINS("gh auth status\n", s_requests_text);
    CLI_TEST_ASSERT_CONTAINS("gh issue list --repo " REPORT_REPOSITORY " --state open --search \"orior-report ",
                             s_requests_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("create", s_requests_text);
}

void test_a_report_files_through_the_github_cli_with_its_labels_and_its_body_on_input(void)
{
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_FILED, s_filed_out.type);
    TEST_ASSERT_EQUAL_STRING(TEST_HOME "/issues/9", s_filed_out.url);
    CLI_TEST_ASSERT_CONTAINS("gh issue create --repo " REPORT_REPOSITORY " --title [bug] it fell over --body-file - "
                             "--label bug --label cli\n",
                             s_requests_text);
    TEST_ASSERT_NOT_EQUAL('\0', s_input[0]);
    TEST_ASSERT_EQUAL_STRING("", s_opened);
}

void test_a_repository_with_no_label_of_the_category_takes_the_issue_unlabelled(void)
{
    s_labelled_made = 0;
    s_created = TEST_HOME "/issues/10";
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_FILED, s_filed_out.type);
    TEST_ASSERT_EQUAL_STRING(TEST_HOME "/issues/10", s_filed_out.url);
    CLI_TEST_ASSERT_CONTAINS("--body-file -\n", s_requests_text);
}

void test_a_report_the_github_cli_cannot_file_opens_the_new_issue_page(void)
{
    s_labelled_made = 0;
    s_plain_made = 0;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
    CLI_TEST_ASSERT_CONTAINS(TEST_HOME "/issues/new", s_filed_out.url);
    CLI_TEST_ASSERT_CONTAINS("xdg-open " TEST_HOME "/issues/new", s_opened);
}

void test_a_report_whose_list_of_issues_fails_files_a_new_one(void)
{
    s_list_works = 0;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_FILED, s_filed_out.type);
}

void test_the_github_cli_takes_eighteen_words_of_a_request_at_most(void)
{
    static const char *const s_request[20] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j",
                                              "k", "l", "m", "n", "o", "p", "q", "r", "s", "t"};
    char out[64];
    s_signed_in = 1;
    (void)EMBED_CALL(machine_gh, ReportFileCtx, .request = s_request, .count = 20u, .input = EMBED_NULL, .out = out,
                     .capacity = EMBED_SIZEOF(out));
    TEST_ASSERT_EQUAL_STRING("gh a b c d e f g h i j k l m n o p q r\n", s_requests_text);
}

void test_a_report_whose_body_or_fingerprint_text_runs_past_its_line_still_files(void)
{
    s_fill_capacity = 5ULL * REPORT_FIELD_CAPACITY;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_FILED, s_filed_out.type);
    TEST_ASSERT_EQUAL_STRING("", s_input);
    s_fill_capacity = 0ULL;
    // the second text put is the logs that the fingerprint's text joins to the title
    s_puts = 0u;
    s_fill_put = 2u;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_FILED, s_filed_out.type);
}

void test_a_report_with_no_reach_no_sign_in_or_no_cli_opens_the_new_issue_page(void)
{
    s_reaches = 0;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
    TEST_ASSERT_EQUAL_STRING("", s_requests_text);
    s_reaches = 1;
    s_signed_in = 0;
    report_filed();
    TEST_ASSERT_EQUAL_STRING("gh auth status\n", s_requests_text);
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
    s_signed_in = 1;
    s_gh_starts = 0;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
}

void test_a_report_whose_cells_the_pool_refuses_opens_the_new_issue_page(void)
{
    s_grants = 0u;
    report_filed();
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
    s_grants = ~0u;
    cli_unity_pool_filled(g_machine_owner);
    report_filed();
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
}

void test_an_error_files_once_under_its_first_line_and_its_category(void)
{
    TEST_ASSERT_EQUAL_INT(1, error_filed("  it broke  \r\nmore lines"));
    CLI_TEST_ASSERT_CONTAINS("--title [bug] build: it broke --body-file", s_requests_text);
    TEST_ASSERT_EQUAL_STRING("", s_opened);
    TEST_ASSERT_EQUAL_INT(0, error_filed("  it broke  \r\nother lines"));
}

void test_an_error_with_no_message_is_titled_error_and_one_past_a_hundred_characters_is_cut(void)
{
    static char s_long[256];
    TEST_ASSERT_EQUAL_INT(1, error_filed(""));
    CLI_TEST_ASSERT_CONTAINS("--title [bug] build: error --body-file", s_requests_text);
    s_requests.at = 0ULL;
    for (unsigned int at = 0u; at < 120u; at += 1u)
    {
        s_long[2u * at] = '\xc3';
        s_long[(2u * at) + 1u] = '\xa9';
    }
    s_long[240] = '\0';
    TEST_ASSERT_EQUAL_INT(1, error_filed(s_long));
    // "build: " is seven of the hundred characters, and so the title keeps 93 of the message's
    static char s_title[256];
    VerbaLinea title = {s_title, EMBED_SIZEOF(s_title), 0ULL};
    mmgr_line_put(&title, "--title [bug] build: ");
    mmgr_line_put_n(&title, s_long, 186ULL);
    mmgr_line_put(&title, " --body-file");
    (void)mmgr_line_finish(&title);
    CLI_TEST_ASSERT_CONTAINS(s_title, s_requests_text);
    TEST_ASSERT_EQUAL_INT(1, error_filed("\nfirst line empty"));
}

void test_no_more_errors_file_than_a_run_files_on_its_own(void)
{
    static const char *const s_errors[6] = {"one", "two", "three", "four", "five", "six"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, error_filed(s_errors[at]));
    }
    TEST_ASSERT_EQUAL_INT(0, error_filed(s_errors[5]));
}

void test_an_error_files_nothing_where_reports_are_not_filed_on_their_own_or_the_network_is_off(void)
{
    s_auto = 0;
    TEST_ASSERT_EQUAL_INT(0, error_filed("it broke"));
    s_auto = 1;
    s_net_off = 1;
    TEST_ASSERT_EQUAL_INT(0, error_filed("it broke"));
    TEST_ASSERT_EQUAL_STRING("", s_requests_text);
}

void test_an_error_whose_message_runs_past_its_line_files_with_none(void)
{
    static char s_huge[5u << 20u];
    memor.set(&(MemoriaCfg){.dst = s_huge, .val = 'a', .bytes = EMBED_SIZEOF(s_huge) - 1u});
    s_huge[EMBED_SIZEOF(s_huge) - 1u] = '\0';
    TEST_ASSERT_EQUAL_INT(1, error_filed(s_huge));
}

void test_an_error_whose_first_line_starts_no_character_is_cut_at_the_end_of_its_title(void)
{
    static char s_odd[601];
    memor.set(&(MemoriaCfg){.dst = s_odd, .val = 0x80, .bytes = 600u});
    s_odd[600] = '\0';
    TEST_ASSERT_EQUAL_INT(1, error_filed(s_odd));
    CLI_TEST_ASSERT_CONTAINS("--title [bug] build: \x80", s_requests_text);
}

void test_an_error_whose_cells_the_pool_refuses_still_files_with_what_it_has(void)
{
    cli_unity_pool_filled(g_machine_owner);
    TEST_ASSERT_EQUAL_INT(1, error_filed("it broke"));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_UINT(FILED_PAGE, s_filed_out.type);
}
