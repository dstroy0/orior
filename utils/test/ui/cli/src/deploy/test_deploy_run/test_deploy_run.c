// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_run.c
#include "includes/base/pool/pool.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The deployments that deploy.json gives, whether its read succeeds, and the places of the one the case runs. A place
// whose text starts with "here" is the local machine
static CliDeployment s_deployments[2];
static const char *s_to[4];
static const char *s_exclude[2];
static int s_read_ok;
// the place whose text the read refuses, ~0u for none
static unsigned int s_place_refused;
// whether the gather and the roll back succeed, and the files that the gather sends and leaves out
static int s_gather_ok;
static int s_roll_back_ok;
static CliDeploySent s_sent[2];
static unsigned int s_sents;
static CliDeployPair s_out[1];
static unsigned int s_outs;
// The places that the code cannot reach and that a send fails to, each a bit of its index. Whether a remote run,
// a removal and the work of a send succeed. The time of the head's commit, and whether git gives one
static unsigned int s_unreachable;
static unsigned int s_send_fails;
static int s_remote_ok;
static int s_remove_ok;
static int s_work_ok;
static long long s_head_when;
static int s_head_found;
// the remote lines that ran, each after a newline, the records written and the prunes
static char s_remote[1024];
static unsigned int s_records;
static unsigned int s_prunes;
// the lines that the run printed, each after a newline
static char s_printed[4096];

// `text` put after what `out` holds, which has room for `size`, ended
static void appended(char *out, unsigned long long size, const char *text)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = size});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out + at, .src = text, .cap = size - at});
}

static int read_given(const CliDeployRootCtx *args)
{
    if (!s_read_ok)
    {
        mmgr_line_put(args->err_msg, "deploy.json: cannot read it");
        return 0;
    }
    *args->deployments = s_deployments;
    *args->count_pointer = 2u;
    return 1;
}

static int place_given(const CliDeployTextCtx *args)
{
    if (args->run->positions == s_place_refused)
    {
        mmgr_line_put(args->err_msg, "no such place");
        return 0;
    }
    CliDeployPosition *const place = args->position_out;
    memor.set(&(MemoriaCfg){.dst = place, .val = 0, .bytes = EMBED_SIZEOF(*place)});
    place->here = cellul.starts(&(CatenaFinitaCfg){.src = args->text, .other = "here", .cap = POOL_BYTES});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = place->address.name, .src = args->text, .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = place->address.folder, .src = "/srv/app", .cap = PATH_MAX_LEN});
    return 1;
}

static int gather_given(const CliDeployTextCtx *args)
{
    if (!s_gather_ok)
    {
        mmgr_line_put(args->err_msg, "the walk failed");
        return 0;
    }
    args->run->sent = s_sent;
    args->run->sents = s_sents;
    args->run->out = s_out;
    args->run->outs = s_outs;
    return 1;
}

static int roll_back_given(const CliDeployTextCtx *args)
{
    if (!s_roll_back_ok)
    {
        mmgr_line_put(args->err_msg, "no release to go back to");
    }
    return s_roll_back_ok;
}

static void name_given(const CliDeploySizeCtx *args)
{
    mmgr_line_put(args->out, args->place->address.name);
}

static const char *folder_given(const CliDeploySizeCtx *args)
{
    return args->place->address.folder;
}

static int remote_given(const CliDeploySizeCtx *args)
{
    appended(s_remote, EMBED_SIZEOF(s_remote), "\n");
    appended(s_remote, EMBED_SIZEOF(s_remote), args->line_text);
    if (!s_remote_ok)
    {
        mmgr_line_put(args->err_msg, "ssh failed");
    }
    return s_remote_ok;
}

static int existing_given(const CliDeployErrMsgIndexCtx *args)
{
    if ((s_unreachable & (1u << args->index)) != 0u)
    {
        mmgr_line_put(args->err_msg, "connection refused");
        return 0;
    }
    return 1;
}

static void record_given(const CliDeployErrMsgIndexCtx *args)
{
    (void)args;
    s_records += 1u;
}

static int remove_given(const CliDeployErrMsgIndexCtx *args)
{
    if (!s_remove_ok)
    {
        mmgr_line_put(args->err_msg, "cannot remove");
    }
    return s_remove_ok;
}

static int send_given(const CliDeployErrMsgCtx *args)
{
    if ((s_send_fails & (1u << args->index)) != 0u)
    {
        mmgr_line_put(args->err_msg, "the disk is full");
        return 0;
    }
    return 1;
}

static void switch_given(const CliDeployOutCtx *args)
{
    mmgr_line_put(args->out, "switch ");
    mmgr_line_put(args->out, args->folder);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_put(args->out, args->release);
}

static void prune_given(const CliDeployIndexCtx *args)
{
    (void)args;
    s_prunes += 1u;
}

static void release_name_given(const CliDeployOutSecondsCtx *args)
{
    mmgr_line_put(args->out, "r1");
}

static int head_given(const CliGitRootCommitCfg *args)
{
    *args->when = s_head_when;
    return s_head_found;
}

// whether a send's job starts: the stand-in then runs the send itself before it answers
static int s_jobs_start;

static int job_start_given(const ThreadCtx *args)
{
    if (!s_jobs_start)
    {
        return 0;
    }
    args->thread->run(args->thread->context);
    return 1;
}

static void job_waited_given(const ThreadCtx *args)
{
    (void)args;
}

// a send's work: the test's own bytes, as no send of the test reads it
static _Alignas(16) unsigned char s_work[64];

static CliDeployWork *work_given(void)
{
    // Explicit cast gives the test's bytes as the work that the stand-in send takes and never reads
    return s_work_ok ? (CliDeployWork *)(void *)s_work : EMBED_NULL;
}

static void work_released_given(CliDeployWork *work)
{
    (void)work;
}

static const CliDeployRootNsTable s_test_read = {.read = read_given};
static const CliDeployTextNs s_test_text = {.place = place_given, .gather = gather_given, .roll_back = roll_back_given};
static const CliDeploySizeNs s_test_size = {
    .position_name = name_given, .position_folder = folder_given, .remote_run = remote_given};
static const CliDeployErrMsgIndexNs s_test_index = {
    .existing = existing_given, .record = record_given, .remove = remove_given};
static const CliDeployErrMsgNs s_test_send = {.send_to = send_given};
static const CliDeployOutNs s_test_switch = {.switch_line = switch_given};
static const CliDeployIndexNs s_test_prune = {.prune = prune_given};
static const CliDeployOutSecondsNs s_test_release = {.release_name = release_name_given};
static const CliGitRootCommitNs s_test_head = {.head = head_given};
static const ThreadNs s_test_threads = {.job_start = job_start_given, .job_waited = job_waited_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes, as another thread that
// fills the pool before the take. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's deploy.json, places, files, remote runs, sends, release, head, work and
// guard
#define g_platform_guard s_test_guard
#define cli_deploy_root_internal s_test_read
#define cli_deploy_text_internal s_test_text
#define cli_deploy_size_internal s_test_size
#define cli_deploy_err_msg_index_internal s_test_index
#define cli_deploy_err_msg_internal s_test_send
#define cli_deploy_out_internal s_test_switch
#define cli_deploy_index_internal s_test_prune
#define cli_deploy_out_seconds_internal s_test_release
#define cli_git_root_commit s_test_head
#define thread_internal s_test_threads
#define cli_deploy_work_taken work_given
#define cli_deploy_work_released work_released_given
#include "ui/cli/src/deploy/deploy_run.c"
#undef g_platform_guard
#undef cli_deploy_root_internal
#undef cli_deploy_text_internal
#undef cli_deploy_size_internal
#undef cli_deploy_err_msg_index_internal
#undef cli_deploy_err_msg_internal
#undef cli_deploy_out_internal
#undef cli_deploy_index_internal
#undef cli_deploy_out_seconds_internal
#undef cli_git_root_commit
#undef thread_internal
#undef cli_deploy_work_taken
#undef cli_deploy_work_released

// what a run says of why it failed
static char s_why[4096];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static void printed_given(const EachLineSizeCfg *args)
{
    appended(s_printed, EMBED_SIZEOF(s_printed), "\n");
    VerbaLinea line = {s_printed, EMBED_SIZEOF(s_printed), CLI_UNITY_LENGTH(s_printed)};
    mmgr_line_put_n(&line, args->line, args->size);
    (void)mmgr_line_finish(&line);
}

// the deployment `name` run with `act`: whether it ran
static int ran(const char *name, int act, int remove)
{
    return EMBED_CALL(cli_deploy_run, CliDeployRootCfg, .root = "/r", .name = name, .act = act, .replace = 0,
                      .remove = remove, .print = printed_given, .context = EMBED_NULL, .err_msg = &s_err);
}

// the text of why the run failed, ended
static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// whether what the run printed holds `part`
static int printed_holds(const char *part)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_printed, .cap = EMBED_SIZEOF(s_printed), .other = part, .other_cap = POOL_BYTES}) != EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_to[0] = "web1";
    s_to[1] = "here";
    s_exclude[0] = "*.log";
    memor.set(&(MemoriaCfg){.dst = s_deployments, .val = 0, .bytes = EMBED_SIZEOF(s_deployments)});
    s_deployments[0].name = "staging";
    s_deployments[1].name = "prod";
    s_deployments[1].from = "dist";
    s_deployments[1].to = s_to;
    s_deployments[1].tos = 2u;
    s_deployments[1].exclude = s_exclude;
    s_deployments[1].excludes = 1u;
    s_deployments[1].retain = 3ULL;
    s_read_ok = 1;
    s_place_refused = ~0u;
    s_gather_ok = 1;
    s_roll_back_ok = 1;
    s_sent[0] = (CliDeploySent){"index.html", 0644u, ""};
    s_sent[1] = (CliDeploySent){"app.js", 0644u, ""};
    s_sents = 2u;
    s_out[0] = (CliDeployPair){"debug.log", "*.log"};
    s_outs = 1u;
    s_unreachable = 0u;
    s_send_fails = 0u;
    s_remote_ok = 1;
    s_remove_ok = 1;
    s_work_ok = 1;
    s_head_when = 1700000000LL;
    s_head_found = 1;
    s_jobs_start = 0;
    s_remote[0] = '\0';
    s_records = 0u;
    s_prunes = 0u;
    s_printed[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_preview_shows_what_goes_where_and_sends_nothing(void)
{
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_TRUE(printed_holds("\n2 files of dist go to 2 places"));
    TEST_ASSERT_TRUE(printed_holds("\nleft out: debug.log, by *.log"));
    TEST_ASSERT_TRUE(printed_holds("\nweb1 gets a new release, which it switches to once every place has one"));
    TEST_ASSERT_TRUE(printed_holds("\nindex.html → /srv/app/releases/<new>/index.html"));
    TEST_ASSERT_TRUE(printed_holds("\nhere takes the files into its folder directly"));
    TEST_ASSERT_TRUE(printed_holds("\napp.js → /srv/app/app.js"));
    TEST_ASSERT_EQUAL_STRING("", s_remote);
    TEST_ASSERT_EQUAL_UINT(0u, s_records);
}

void test_a_preview_of_a_place_it_cannot_reach_says_so_and_goes_on(void)
{
    s_unreachable = 1u;
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_TRUE(printed_holds("\nweb1 is not reachable: connection refused"));
}

void test_a_send_turns_each_machine_to_its_release_once_every_place_has_it(void)
{
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("\nswitch /srv/app r1", s_remote);
    TEST_ASSERT_TRUE(printed_holds("\nweb1 now runs release r1"));
    TEST_ASSERT_TRUE(printed_holds("\nhere has the files"));
    TEST_ASSERT_EQUAL_UINT(2u, s_records);
    TEST_ASSERT_EQUAL_UINT(1u, s_prunes);
}

void test_a_send_with_no_commit_time_or_one_before_1970_still_sends(void)
{
    s_head_found = 0;
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_SEND, 0));
    s_head_found = 1;
    s_head_when = -5LL;
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_SEND, 0));
}

void test_a_send_that_removes_takes_the_files_away_where_they_are_in_place(void)
{
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_SEND, 1));
    s_remove_ok = 0;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_SEND, 1));
    TEST_ASSERT_EQUAL_STRING("cannot remove", why_read());
}

void test_a_send_to_a_place_it_cannot_reach_fails_before_it_sends(void)
{
    s_unreachable = 2u;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("here is not reachable: connection refused", why_read());
}

void test_a_place_that_fails_its_send_takes_each_new_release_away_and_names_why(void)
{
    s_to[2] = "web2";
    s_deployments[1].tos = 3u;
    s_send_fails = 4u;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("1 of 3 places failed", why_read());
    TEST_ASSERT_EQUAL_STRING("\nrm -rf '/srv/app/releases/r1'", s_remote);
    TEST_ASSERT_TRUE(printed_holds("\nno machine was turned to the new release, and each runs the release it had: "
                                   "web2: the disk is full"));
}

void test_a_failed_run_whose_summary_finds_no_cell_still_fails_and_prints_no_summary(void)
{
    s_to[2] = "web2";
    s_deployments[1].tos = 3u;
    s_send_fails = 4u;
    // the summary's cell for three places, as run_fail sizes it
    s_refused_size = (3u * (ERR_MSG_MAX_LEN + (2u * PATH_MAX_LEN) + 8u)) + 128u;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("1 of 3 places failed", why_read());
    TEST_ASSERT_EQUAL_STRING("\nrm -rf '/srv/app/releases/r1'", s_remote);
    TEST_ASSERT_FALSE(printed_holds("no machine was turned"));
}

void test_sends_whose_work_finds_no_cell_all_fail(void)
{
    s_work_ok = 0;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("2 of 2 places failed", why_read());
    TEST_ASSERT_TRUE(printed_holds("web1: the cells cannot meet what the place's send works in; here: the cells"));
}

void test_a_turn_that_does_not_run_names_the_place_and_why(void)
{
    s_remote_ok = 0;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("web1: ssh failed", why_read());
}

void test_a_roll_back_goes_back_with_no_send(void)
{
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_ROLL_BACK, 0));
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    s_roll_back_ok = 0;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_ROLL_BACK, 0));
    TEST_ASSERT_EQUAL_STRING("no release to go back to", why_read());
}

void test_a_deployment_that_is_not_there_or_that_cannot_be_read_says_so(void)
{
    TEST_ASSERT_FALSE(ran("dev", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_EQUAL_STRING("deploy.json has no deployment dev", why_read());
    s_err.at = 0ULL;
    s_read_ok = 0;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_EQUAL_STRING("deploy.json: cannot read it", why_read());
}

void test_a_deployment_with_no_destination_says_so(void)
{
    TEST_ASSERT_FALSE(ran("staging", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_EQUAL_STRING("staging has no destination", why_read());
}

void test_a_place_that_cannot_be_read_or_a_gather_that_fails_fails_the_run(void)
{
    s_place_refused = 1u;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_EQUAL_STRING("no such place", why_read());
    s_err.at = 0ULL;
    s_place_refused = ~0u;
    s_gather_ok = 0;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_EQUAL_STRING("the walk failed", why_read());
}

void test_more_places_than_the_pool_holds_say_so(void)
{
    static const char *many[4096];
    for (unsigned int at = 0u; at < 4096u; at += 1u)
    {
        many[at] = "web";
    }
    s_deployments[1].to = many;
    s_deployments[1].tos = 4096u;
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-run.deploy-json-more-entries"), why_read());
}

void test_a_run_with_no_room_for_its_record_says_so(void)
{
    cli_unity_pool_filled(g_deploy_owner);
    TEST_ASSERT_FALSE(ran("prod", CLI_DEPLOY_PREVIEW, 0));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-run.cells-cannot-meet-run"), why_read());
}

void test_a_deployment_in_place_sends_every_place_its_files_directly(void)
{
    s_deployments[1].in_position = 1;
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_STRING("", s_remote);
    TEST_ASSERT_TRUE(printed_holds("\nweb1 has the files"));
}

void test_sends_whose_jobs_start_send_on_them(void)
{
    s_jobs_start = 1;
    TEST_ASSERT_TRUE(ran("prod", CLI_DEPLOY_SEND, 0));
    TEST_ASSERT_EQUAL_UINT(2u, s_records);
}
