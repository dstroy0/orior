// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_mode.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_mode.c
#include "includes/base/pool/pool.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether the link begins, what each send answers, and whether a step of the link and of the ssh works
static int s_link_begins;
static unsigned int s_send_answer;
static int s_link_steps;
static int s_ssh_steps;
// whether the ssh begins and the system gives its paths, and whether the way's program starts and the worker starts
static int s_ssh_begins;
static int s_paths_given;
static int s_program_starts;
static int s_worker_starts;
// Whether the way's command passes the words' room, and what an offer to the program's input answers. Also what a
// read of its output gives, and whether it ended
static int s_words_full;
static long long s_offer;
static unsigned long long s_read_count;
static int s_read_ended;
// whether the program ends on its own once its input closes
static int s_ends_alone;
// The calls of the parts, each a word after a space: the link's, the ssh's, the program's and the parts' that take
// the bodies. Also the channels that the link sent, each a digit after a space
static char s_calls[1024];
static char s_sent[256];
// the reads of the clock, and how far each moves it
static unsigned long long s_now;
static unsigned long long s_step;
// the receiver of the link's bodies, as the mode gave it to the link
static CliRemoteRecvFn s_recv;

// `word` put after a space at the end of the calls
static void called(const char *word)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = s_calls, .cap = EMBED_SIZEOF(s_calls)});
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), at};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static int link_begun_given(const CliRemoteCfg *args)
{
    called("begun");
    s_recv = args->recv;
    if (!s_link_begins)
    {
        mmgr_line_put(args->err_msg, "no room for the link");
    }
    return s_link_begins;
}

static void link_attached_given(const CliRemoteCfg *args)
{
    called("attached");
    args->link->attached = 1;
}

static void link_detached_given(const CliRemoteCfg *args)
{
    called("detached");
    args->link->attached = 0;
}

static unsigned int link_sent_given(const CliRemoteCfg *args)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = s_sent, .cap = EMBED_SIZEOF(s_sent)});
    VerbaLinea line = {s_sent, EMBED_SIZEOF(s_sent), at};
    mmgr_line_ch(&line, ' ');
    mmgr_line_decimal(&line, args->channel, 1u);
    (void)mmgr_line_finish(&line);
    return s_send_answer;
}

// whether a step moves the link's state, and the steps after which the mode stops, 0 for none
static int s_state_moves;
static unsigned int s_stop_after;
// the word of the mode that says it runs, which the source holds and setUp points at
static embed_atomic_u32 *s_running;

static int link_step_given(const CliRemoteCfg *args)
{
    args->link->state += s_state_moves ? 1u : 0u;
    if ((s_stop_after != 0u) && (--s_stop_after == 0u))
    {
        EMBED_ATOMIC_STORE(s_running, 0u);
    }
    return s_link_steps;
}

static void link_ended_given(const CliRemoteCfg *args)
{
    (void)args;
    called("ended");
}

static int ssh_begun_given(const CliRemoteSshCfg *args)
{
    called("ssh-begun");
    if (!s_ssh_begins)
    {
        mmgr_line_put(args->err_msg, "host key refused");
    }
    return s_ssh_begins;
}

static void ssh_transport_given(const CliRemoteSshCfg *args)
{
    *args->transport_out = (CliRemoteTransport){EMBED_NULL, EMBED_NULL, EMBED_NULL};
}

static int ssh_step_given(const CliRemoteSshCfg *args)
{
    (void)args;
    return s_ssh_steps;
}

static void ssh_ended_given(const CliRemoteSshCfg *args)
{
    (void)args;
    called("ssh-ended");
}

static int ssh_paths_given(const CliRemoteSshCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->key_path_out, .src = "/home/u/.ssh/id", .cap = 64u});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->known_hosts_path_out, .src = "/home/u/.ssh/known", .cap = 64u});
    return s_paths_given;
}

static void runs_given(const CliLinkAddressCfg *args)
{
    called("runs");
    args->words->count = 0u;
    args->words->used = 0u;
    args->words->full = 0;
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = args->words,
               .word_text = "docker");
    args->words->full = s_words_full;
}

static int program_started_given(const PlatformStart *start, PlatformProgram *program)
{
    called(start->words[0]);
    if (!s_program_starts)
    {
        return 0;
    }
    program->process = 77ULL;
    program->in = 5ULL;
    program->out = 6ULL;
    return 1;
}

static void pipe_unwaited_given(unsigned long long end)
{
    (void)end;
}

static long long pipe_offered_given(unsigned long long end, const void *bytes, unsigned long long size)
{
    (void)end;
    (void)bytes;
    (void)size;
    return s_offer;
}

static unsigned long long read_ready_given(unsigned long long handle, void *piece, unsigned long long capacity,
                                           int *ended)
{
    (void)handle;
    (void)piece;
    (void)capacity;
    *ended = s_read_ended;
    return s_read_count;
}

static void input_closed_given(PlatformProgram *program)
{
    (void)program;
    called("input-closed");
}

static int ended_within_given(const PlatformProgram *program, unsigned long long microseconds)
{
    (void)program;
    (void)microseconds;
    return s_ends_alone;
}

static unsigned long long tree_stopped_given(PlatformProgram *program, unsigned long long grace, unsigned int code)
{
    (void)program;
    (void)grace;
    (void)code;
    called("tree-stopped");
    return 1ULL;
}

static long long waited_given(PlatformProgram *program)
{
    (void)program;
    return 0LL;
}

static void closed_given(PlatformProgram *program)
{
    (void)program;
    called("closed");
}

// the CLI's thread calls, with the start of the mode's thread that the case gives. Its body follows the source, which
// holds the mark that the thread lives
static int thread_start_given(const ThreadCtx *args);
static const ThreadNs s_test_threads = {
    .thread_start = thread_start_given, .job_start = thread_job_start, .job_waited = thread_job_waited};

static void programs_went_given(const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
    called("went");
}

static void programs_taken_given(const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
    called("programs");
}

static void programs_fresh_given(void)
{
    called("fresh");
}

// whether a step of the programs works
static int s_programs_step;

static int programs_step_given(void)
{
    return s_programs_step;
}

static void programs_linked_given(const CliRemoteProgramsCfg *args)
{
    called((args->link != EMBED_NULL) ? "linked" : "unlinked");
}

static int tree_asked_given(CliRemoteLink *link)
{
    (void)link;
    called("tree-asked");
    return 1;
}

static void tree_taken_given(const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
    called("tree");
}

static void tree_ended_given(void)
{
}

static void views_taken_given(const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
    called("views");
}

static void views_ended_given(void)
{
}

static void symbols_taken_given(const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
    called("symbols");
}

static void symbols_woken_given(void)
{
    called("woken");
}

static void symbols_ended_given(void)
{
}

static unsigned long long clock_given(void)
{
    s_now += s_step;
    return s_now;
}

static const CliRemoteNs s_test_link = {.begun = link_begun_given,
                                        .attached = link_attached_given,
                                        .detached = link_detached_given,
                                        .sent = link_sent_given,
                                        .step = link_step_given,
                                        .ended = link_ended_given};
static const CliRemoteSshNs s_test_ssh = {.begun = ssh_begun_given,
                                          .step = ssh_step_given,
                                          .transport = ssh_transport_given,
                                          .ended = ssh_ended_given,
                                          .paths = ssh_paths_given};
static const CliLinkAddressNs s_test_runs = {.runs = runs_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses one temporary cell of `s_refused_size` bytes. It refuses the cell after
// `s_refused_after` others of its size, as another thread fills the pool between two takes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;
static unsigned int s_refused_after;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    if ((s_refused_size != 0u) && (size == s_refused_size))
    {
        if (s_refused_after == 0u)
        {
            return EMBED_NULL;
        }
        s_refused_after -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_ssh. A macro's own
// name in its body stays the tree's
static int s_tree_own;

// the source compiled here, with the test's link, ssh, way's program, worker, parts, clock and guard
#define g_platform_guard s_test_guard
#define cli_remote (*(s_tree_own ? &cli_remote : &s_test_link))
#define cli_remote_ssh (*(s_tree_own ? &cli_remote_ssh : &s_test_ssh))
#define cli_link_address_table (*(s_tree_own ? &cli_link_address_table : &s_test_runs))
#define platform_program_started (s_tree_own ? platform_program_started : program_started_given)
#define platform_pipe_unwaited (s_tree_own ? platform_pipe_unwaited : pipe_unwaited_given)
#define platform_pipe_offered (s_tree_own ? platform_pipe_offered : pipe_offered_given)
#define platform_program_read_ready (s_tree_own ? platform_program_read_ready : read_ready_given)
#define platform_program_input_closed (s_tree_own ? platform_program_input_closed : input_closed_given)
#define platform_program_ended_within (s_tree_own ? platform_program_ended_within : ended_within_given)
#define platform_program_tree_stopped (s_tree_own ? platform_program_tree_stopped : tree_stopped_given)
#define platform_program_waited (s_tree_own ? platform_program_waited : waited_given)
#define platform_program_closed (s_tree_own ? platform_program_closed : closed_given)
#define thread_internal s_test_threads
#define cli_remote_programs_went (s_tree_own ? cli_remote_programs_went : programs_went_given)
#define cli_remote_programs_taken (s_tree_own ? cli_remote_programs_taken : programs_taken_given)
#define cli_remote_programs_fresh (s_tree_own ? cli_remote_programs_fresh : programs_fresh_given)
#define cli_remote_programs_step (s_tree_own ? cli_remote_programs_step : programs_step_given)
#define cli_remote_programs_linked (s_tree_own ? cli_remote_programs_linked : programs_linked_given)
#define cli_remote_tree_asked (s_tree_own ? cli_remote_tree_asked : tree_asked_given)
#define cli_remote_tree_taken (s_tree_own ? cli_remote_tree_taken : tree_taken_given)
#define cli_remote_tree_ended (s_tree_own ? cli_remote_tree_ended : tree_ended_given)
#define cli_remote_views_taken (s_tree_own ? cli_remote_views_taken : views_taken_given)
#define cli_remote_views_ended (s_tree_own ? cli_remote_views_ended : views_ended_given)
#define cli_remote_symbols_taken (s_tree_own ? cli_remote_symbols_taken : symbols_taken_given)
#define cli_remote_symbols_woken (s_tree_own ? cli_remote_symbols_woken : symbols_woken_given)
#define cli_remote_symbols_ended (s_tree_own ? cli_remote_symbols_ended : symbols_ended_given)
#define clock_milliseconds (s_tree_own ? clock_milliseconds : clock_given)
#include "includes/codecs/chacha20/chacha20.h"
#include "includes/codecs/ed25519/x25519.h"
#include "includes/develop/servers/servers.h"
#include "ui/cli/src/remote/remote_mode.c"
#include "ui/cli/src/remote/remote_ssh.h"
#undef g_platform_guard
#undef cli_remote
#undef cli_remote_ssh
#undef cli_link_address_table
#undef platform_program_started
#undef platform_pipe_unwaited
#undef platform_pipe_offered
#undef platform_program_read_ready
#undef platform_program_input_closed
#undef platform_program_ended_within
#undef platform_program_tree_stopped
#undef platform_program_waited
#undef platform_program_closed
#undef thread_internal
#undef cli_remote_programs_went
#undef cli_remote_programs_taken
#undef cli_remote_programs_fresh
#undef cli_remote_programs_step
#undef cli_remote_programs_linked
#undef cli_remote_tree_asked
#undef cli_remote_tree_taken
#undef cli_remote_tree_ended
#undef cli_remote_views_taken
#undef cli_remote_views_ended
#undef cli_remote_symbols_taken
#undef cli_remote_symbols_woken
#undef cli_remote_symbols_ended
#undef clock_milliseconds

// The tree's start, or the start that the case gives. That start runs no thread, and it refuses where the case says.
// A start that holds marks the thread as ended. The end of the mode thus waits for nothing
static int thread_start_given(const ThreadCtx *args)
{
    if (s_tree_own)
    {
        return thread_internal.thread_start(args);
    }
    if (s_worker_starts)
    {
        EMBED_ATOMIC_STORE(&s_mode.thread_live, 0u);
    }
    return s_worker_starts;
}

// what a call says of why it failed
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// the mode begun over `way`: whether it began
static int begun_over(unsigned int way)
{
    return cli_remote_mode_begun(&(CliRemoteModeCfg){.host = "box",
                                                     .user = "u",
                                                     .command = "imp sessions remote-serve",
                                                     .program = "/bin/imp",
                                                     .folder = "/w",
                                                     .way = way,
                                                     .rekey_bytes = 1ULL << 30u,
                                                     .err_msg = &s_err});
}

// the text of why the call failed, ended
static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// a message of `size` bytes queued on `channel`: what the queue answers
static unsigned int queued(unsigned int channel, unsigned long long size)
{
    static const unsigned char bytes[8] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u};
    return cli_remote_mode_sent(channel, bytes, size, &s_err);
}

// one turn of the mode's thread on the case's thread: whether it did work
static int turned(void)
{
    int worked = 0;
    (void)mode_turn(&worked);
    return worked;
}

static void remote_mode_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_refused_after = 0u;
    s_running = &s_mode.running;
    cli_remote_mode_ended();
    EMBED_ATOMIC_STORE(&s_mode.running, 0u);
    s_link_begins = 1;
    s_send_answer = CLI_REMOTE_QUEUED;
    s_link_steps = 0;
    s_ssh_steps = 0;
    s_ssh_begins = 1;
    s_paths_given = 1;
    s_program_starts = 1;
    s_worker_starts = 1;
    s_words_full = 0;
    s_offer = 0LL;
    s_read_count = 0ULL;
    s_read_ended = 0;
    s_ends_alone = 1;
    s_state_moves = 1;
    s_stop_after = 0u;
    s_programs_step = 0;
    s_calls[0] = '\0';
    s_sent[0] = '\0';
    s_now = 1000ULL;
    s_step = 0ULL;
    s_recv = EMBED_NULL;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

static void remote_mode_tear_down(void)
{
    cli_remote_mode_ended();
    cli_unity_pool_emptied();
}

void test_the_mode_over_ssh_joins_asks_for_the_tree_and_links_the_programs(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_STRING(" begun ssh-begun attached tree-asked linked", s_calls);
    TEST_ASSERT_EQUAL_UINT(0u, cli_remote_mode_state());
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.remote-mode-runs-already"), why_read());
    s_calls[0] = '\0';
    cli_remote_mode_ended();
    TEST_ASSERT_EQUAL_STRING(" unlinked fresh ssh-ended ended", s_calls);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_NONE, cli_remote_mode_state());
}

void test_the_mode_on_this_machine_runs_the_far_imp_itself(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_LOCAL));
    TEST_ASSERT_EQUAL_STRING(" begun /bin/imp attached tree-asked linked", s_calls);
    s_calls[0] = '\0';
    s_ends_alone = 0;
    cli_remote_mode_ended();
    TEST_ASSERT_EQUAL_STRING(" unlinked fresh input-closed tree-stopped closed ended", s_calls);
}

void test_the_mode_over_docker_runs_the_ways_command(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_DOCKER));
    TEST_ASSERT_EQUAL_STRING(" begun runs docker attached tree-asked linked", s_calls);
    s_calls[0] = '\0';
    cli_remote_mode_ended();
    TEST_ASSERT_EQUAL_STRING(" unlinked fresh input-closed closed ended", s_calls);
}

void test_a_way_of_no_name_the_mode_knows_names_the_host_alone(void)
{
    TEST_ASSERT_TRUE(begun_over(9u));
}

void test_a_ways_command_past_its_room_or_a_program_that_does_not_start_fails_the_join(void)
{
    s_words_full = 1;
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_WSL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.command-remote-host-longer"), why_read());
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = s_calls, .cap = EMBED_SIZEOF(s_calls), .other = " ended", .other_cap = POOL_BYTES}) !=
                     EMBED_NULL);
    s_words_full = 0;
    s_program_starts = 0;
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_WSL));
}

void test_a_way_with_no_room_for_its_words_says_so(void)
{
    cli_unity_pool_filled(g_remote_owner);
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_DOCKER));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.not-enough-memory-start"), why_read());
}

void test_a_way_whose_address_finds_no_cell_after_its_words_did_gives_the_words_back(void)
{
    s_refused_size = EMBED_SIZEOF(CliLinkAddress);
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_DOCKER));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.not-enough-memory-start"), why_read());
    TEST_ASSERT_EQUAL_STRING(" begun ended", s_calls);
}

void test_an_ssh_that_does_not_begin_reports_why(void)
{
    s_ssh_begins = 0;
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_STRING("host key refused", why_read());
}

void test_an_ssh_with_no_home_for_its_key_or_a_link_that_does_not_begin_fails(void)
{
    s_paths_given = 0;
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.system-no-home-folder"), why_read());
    s_err.at = 0ULL;
    s_paths_given = 1;
    s_link_begins = 0;
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_STRING("no room for the link", why_read());
}

void test_a_mode_whose_thread_does_not_start_lets_every_part_go(void)
{
    s_worker_starts = 0;
    TEST_ASSERT_FALSE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.thread-remote-mode-did"), why_read());
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){.src = s_calls,
                                                    .cap = EMBED_SIZEOF(s_calls),
                                                    .other = " linked unlinked ssh-ended ended",
                                                    .other_cap = POOL_BYTES}) != EMBED_NULL);
}

void test_a_message_is_refused_where_the_mode_does_not_run(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_REFUSED, queued(CLI_REMOTE_TREE, 4ULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.remote-mode-does-not"), why_read());
}

void test_each_message_queued_goes_into_the_link_in_order_and_the_programs_learn_theirs(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, queued(CLI_REMOTE_TREE, 4ULL));
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, queued(CLI_REMOTE_PROGRAMS, 0ULL));
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(turned());
    TEST_ASSERT_EQUAL_STRING(" 2 1", s_sent);
    TEST_ASSERT_EQUAL_STRING(" went woken", s_calls);
    // a turn with nothing to send works on nothing
    s_calls[0] = '\0';
    TEST_ASSERT_FALSE(turned());
}

void test_a_message_that_finds_the_link_busy_waits_for_the_next_turn(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    (void)queued(CLI_REMOTE_PROGRAMS, 4ULL);
    s_send_answer = CLI_REMOTE_BUSY;
    TEST_ASSERT_FALSE(turned());
    TEST_ASSERT_NOT_NULL(s_out_waiting);
    s_send_answer = CLI_REMOTE_QUEUED;
    TEST_ASSERT_TRUE(turned());
    TEST_ASSERT_NULL(s_out_waiting);
}

void test_a_message_whose_bytes_find_no_cell_waits_and_a_message_with_no_cell_is_refused(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    (void)queued(CLI_REMOTE_TREE, 4ULL);
    cli_unity_pool_filled(g_remote_owner);
    TEST_ASSERT_FALSE(turned());
    TEST_ASSERT_NOT_NULL(s_out_waiting);
    cli_unity_pool_emptied();
    // a message past every movable cell
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_REFUSED,
                           cli_remote_mode_sent(CLI_REMOTE_TREE, (const unsigned char *)"x", 1ULL << 40u, &s_err));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-mode.not-enough-memory-message"), why_read());
}

void test_the_bodies_of_the_link_go_to_their_parts_and_a_new_session_asks_for_the_tree(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    s_calls[0] = '\0';
    const unsigned char body[1] = {0u};
    s_recv(EMBED_NULL, CLI_REMOTE_PROGRAMS, body, 1ULL);
    s_recv(EMBED_NULL, CLI_REMOTE_TREE, body, 1ULL);
    s_recv(EMBED_NULL, CLI_REMOTE_VIEWS, body, 1ULL);
    s_recv(EMBED_NULL, CLI_REMOTE_SYMBOLS, body, 1ULL);
    s_recv(EMBED_NULL, CLI_REMOTE_FRESH, body, 0ULL);
    s_recv(EMBED_NULL, 77u, body, 1ULL);
    TEST_ASSERT_EQUAL_STRING(" programs tree views symbols fresh tree-asked", s_calls);
}

void test_a_lost_ssh_joins_again_once_its_moment_comes(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    s_ssh_steps = 1;
    s_mode.ssh.state = CLI_SSH_FAILED;
    s_calls[0] = '\0';
    (void)turned();
    TEST_ASSERT_EQUAL_STRING(" ssh-ended detached woken", s_calls);
    // the next join comes once the moment of the retry passes
    s_mode.ssh.state = 0u;
    s_step = CLI_REMOTE_MODE_RETRY_MS;
    s_calls[0] = '\0';
    (void)turned();
    TEST_ASSERT_EQUAL_STRING(" ssh-begun attached woken", s_calls);
    // the mode loses an ssh that ended the same way
    s_mode.ssh.state = CLI_SSH_ENDED;
    s_step = 0ULL;
    s_calls[0] = '\0';
    (void)turned();
    TEST_ASSERT_EQUAL_STRING(" ssh-ended detached woken", s_calls);
}

void test_a_link_that_let_go_of_its_stream_is_joined_again(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_DOCKER));
    s_mode.link.attached = 0;
    s_link_steps = 1;
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(turned());
    TEST_ASSERT_EQUAL_STRING(" input-closed closed detached woken", s_calls);
}

void test_the_ways_program_carries_the_link_on_its_pipes(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_DOCKER));
    const CliRemoteTransport transport = {mode_piped_write, mode_piped_read, EMBED_NULL};
    unsigned char bytes[4] = {0u};
    s_offer = 4LL;
    TEST_ASSERT_EQUAL_INT64(4LL, transport.write(EMBED_NULL, bytes, 4ULL));
    TEST_ASSERT_FALSE(s_mode.piped_ended);
    s_read_count = 3ULL;
    TEST_ASSERT_EQUAL_INT64(3LL, transport.read(EMBED_NULL, bytes, 4ULL));
    s_read_count = 0ULL;
    TEST_ASSERT_EQUAL_INT64(0LL, transport.read(EMBED_NULL, bytes, 4ULL));
    TEST_ASSERT_FALSE(s_mode.piped_ended);
    // a read that ended and a write that ended each mark the pipe ended
    s_read_ended = 1;
    TEST_ASSERT_EQUAL_INT64(-1LL, transport.read(EMBED_NULL, bytes, 4ULL));
    TEST_ASSERT_TRUE(s_mode.piped_ended);
    s_mode.piped_ended = 0;
    s_offer = -1LL;
    TEST_ASSERT_EQUAL_INT64(-1LL, transport.write(EMBED_NULL, bytes, 4ULL));
    TEST_ASSERT_TRUE(mode_way_lost());
}

void test_the_modes_thread_turns_until_the_mode_ends(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    // the first turn works on nothing and the thread rests, and the mode stops at the second
    s_stop_after = 2u;
    mode_thread(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_NONE, cli_remote_mode_state());
}

void test_a_mode_with_no_program_or_folder_named_begins_without_them(void)
{
    TEST_ASSERT_TRUE(cli_remote_mode_begun(
        &(CliRemoteModeCfg){.host = "box", .user = "u", .command = "imp", .way = CLI_LINK_DOCKER, .err_msg = &s_err}));
    TEST_ASSERT_EQUAL_STRING("", s_mode.program);
    TEST_ASSERT_EQUAL_STRING("", s_mode.folder);
}

void test_the_messages_that_wait_as_the_mode_ends_go_back_unsent(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    (void)queued(CLI_REMOTE_TREE, 4ULL);
    (void)queued(CLI_REMOTE_TREE, 4ULL);
    s_send_answer = CLI_REMOTE_BUSY;
    (void)turned();
    TEST_ASSERT_NOT_NULL(s_out_waiting);
    cli_remote_mode_ended();
    TEST_ASSERT_NULL(s_out_waiting);
    TEST_ASSERT_EQUAL_STRING(" 2", s_sent);
}

void test_a_turn_over_docker_while_joined_steps_no_ssh(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_DOCKER));
    s_ssh_steps = 1;
    s_state_moves = 0;
    s_calls[0] = '\0';
    TEST_ASSERT_FALSE(turned());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_write_after_the_pipe_ended_keeps_it_ended(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_DOCKER));
    s_mode.piped_ended = 1;
    s_offer = 4LL;
    unsigned char bytes[4] = {0u};
    TEST_ASSERT_EQUAL_INT64(4LL, mode_piped_write(EMBED_NULL, bytes, 4ULL));
    TEST_ASSERT_TRUE(s_mode.piped_ended);
}

// the helper that pops the ring after a pause, which the case's thread waits on
static void helper_turns(void *context)
{
    (void)context;
    platform_paused(50ULL);
    (void)turned();
}

void test_a_message_past_every_place_of_the_ring_waits_for_room(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    for (unsigned int at = 0u; at < (1u << MODE_OUT_SHIFT); at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, queued(CLI_REMOTE_VIEWS, 1ULL));
    }
    Thread helper = {helper_turns, EMBED_NULL};
    TEST_ASSERT_TRUE(thread_job_start(&(ThreadCtx){.thread = &helper}));
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_QUEUED, queued(CLI_REMOTE_VIEWS, 1ULL));
    thread_job_waited(&(ThreadCtx){.thread = &helper});
    (void)turned();
}

void test_a_step_of_the_programs_alone_is_work(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_DOCKER));
    s_programs_step = 1;
    TEST_ASSERT_TRUE(turned());
}

void test_the_modes_thread_turns_again_at_once_after_a_turn_that_worked(void)
{
    TEST_ASSERT_TRUE(begun_over(CLI_LINK_SSH));
    s_link_steps = 1;
    s_stop_after = 2u;
    mode_thread(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_NONE, cli_remote_mode_state());
}

// ---- the cases of the first suite test_ssh ----

static void ssh_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
}

static void ssh_tear_down(void)
{
}

// The far host of the live cases, `user@host`, from ORIOR_REMOTE_TEST_HOST: its user into `user` and its host into
// `host`, each sized for 256. 1, or 0 where the variable names none
static int far_host_named(char *user, char *host)
{
    char named[512];
    if (platform_environment("ORIOR_REMOTE_TEST_HOST", named, EMBED_SIZEOF(named)) == 0ULL)
    {
        return 0;
    }
    const char *const at = cellul.chr(&(CatenaFinitaCfg){.src = named, .cap = EMBED_SIZEOF(named), .byte = '@'});
    TEST_ASSERT_NOT_NULL_MESSAGE(at, "ORIOR_REMOTE_TEST_HOST names user@host");
    // the user lies before the @, within the name
    const unsigned long long user_size = (unsigned long long)(at - named);
    memor.cpy(&(MemoriaCfg){.dst = user, .src = named, .bytes = user_size});
    user[user_size] = '\0';
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = host, .src = at + 1, .cap = 256u});
    return 1;
}

// the output of `spawned` read to its end into `out`, sized for `capacity`, ended by a 0: its count
static unsigned long long output_read(PlatformProgram *spawned, char *out, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = spawned->out,
                       .piece = &out[size], .capacity = capacity - 1u - size);
        if (got == 0ULL)
        {
            break;
        }
        size += got;
    }
    out[size] = '\0';
    return size;
}

// The remote mode begun over `way` to the container or the distribution `name`, its far end the imp at `imp` on the
// folder `folder`. A program there writes its system and a line, and ends with 5. Its output and its code must come
// back over the link that the way's program carries
static void way_program_crossed(unsigned int way, const char *name, const char *imp, const char *folder)
{
    char command[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&line, "mkdir -p ");
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, " && ");
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, folder);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int begun = EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = name, .user = "", .command = command,
                                 .way = way, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    static char s_out[4096];
    const char *const shell[4] = {"sh", "-c", "uname -s; echo container_ran; exit 5", EMBED_NULL};
    PlatformProgram spawned;
    err_msg.at = 0ULL;
    const PlatformStart shell_start = {.words = shell, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &shell_start,
                                .program = &spawned, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(cli_remote_program_is(&spawned));
    (void)output_read(&spawned, s_out, EMBED_SIZEOF(s_out));
    TEST_ASSERT_EQUAL_INT64(5LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    CLI_TEST_ASSERT_CONTAINS("Linux\ncontainer_ran\n", s_out);
    cli_remote_mode_ended();
}

// What a listing of the far tree passed on: how many children, and whether the folder and the file that it looks for
// came. Each must come as a folder or a file as it is
typedef struct
{
    unsigned int count;
    const char *folder;
    const char *file;
    int folder_seen;
    int file_seen;
} TreeSeen;

static void tree_child_seen(void *context, const char *name, const char *path, int folder)
{
    TreeSeen *const seen = context;
    (void)path;
    seen->count += 1u;
    seen->folder_seen =
        seen->folder_seen || (folder && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = seen->folder, .cap = 256u}));
    seen->file_seen =
        seen->file_seen || (!folder && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = seen->file, .cap = 256u}));
}

// What an ask of the far tree's declarations passed on: how many, and whether one lay in the file that it looks for
typedef struct
{
    unsigned int count;
    const char *file;
    int file_seen;
} DeclaredSeen;

static void declaration_seen(const EachFoundCfg *args)
{
    DeclaredSeen *const seen = args->context;
    seen->count += 1u;
    seen->file_seen = seen->file_seen ||
                      ((args->path != EMBED_NULL) &&
                       cellul.has(&(CatenaFinitaCfg){
                           .src = args->path, .cap = PATH_MAX_LEN, .other = seen->file, .other_cap = PATH_MAX_LEN}));
}

void test_in_the_remote_mode_over_docker_a_program_runs_in_the_container_and_its_output_and_code_cross_the_link(void)
{
    char container[256];
    char imp[PATH_MAX_LEN];
    if ((platform_environment("ORIOR_REMOTE_TEST_DOCKER", container, EMBED_SIZEOF(container)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_DOCKER_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_DOCKER and ORIOR_REMOTE_TEST_DOCKER_IMP name no container and its imp");
    }
    way_program_crossed(CLI_LINK_DOCKER, container, imp, "/tmp/remote_docker_tree");
}

void test_in_the_remote_mode_over_wsl_a_program_runs_in_the_distribution_and_its_output_and_code_cross_the_link(void)
{
#if !defined(_WIN32)
    // the way's program is wsl, which Windows alone has
    TEST_IGNORE_MESSAGE("a WSL distribution is Windows's");
#endif
    char distribution[256];
    char imp[PATH_MAX_LEN];
    if ((platform_environment("ORIOR_REMOTE_TEST_WSL", distribution, EMBED_SIZEOF(distribution)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_WSL_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_WSL and ORIOR_REMOTE_TEST_WSL_IMP name no distribution and its imp");
    }
    way_program_crossed(CLI_LINK_WSL, distribution, imp, "/tmp/remote_wsl_tree");
}

void test_in_the_remote_mode_the_far_tree_comes_whole_and_lists_each_folder(void)
{
    char user[256];
    char host[256];
    char imp[PATH_MAX_LEN];
    char tree[PATH_MAX_LEN];
    if (!far_host_named(user, host) ||
        (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, EMBED_SIZEOF(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE(
            "ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    char command[(PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int begun = EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                 .command = command, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    // the tree comes once the far host lists it, a few seconds at most for a tree of this size
    TreeSeen top = {0u, "ui", "README.md", 0, 0};
    int listed = 0;
    for (unsigned int wait = 0u; !listed && (wait < 600u); wait += 1u)
    {
        listed = cli_remote_tree_children("", tree_child_seen, &top);
        if (!listed)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(listed, "the far tree did not come");
    TEST_ASSERT_GREATER_THAN_UINT(2u, top.count);
    TEST_ASSERT_TRUE(top.folder_seen);
    TEST_ASSERT_TRUE(top.file_seen);
    TreeSeen ui = {0u, "cli", "README.md", 0, 0};
    TEST_ASSERT_TRUE(cli_remote_tree_children("ui", tree_child_seen, &ui));
    TEST_ASSERT_TRUE(ui.folder_seen);
    TEST_ASSERT_TRUE(ui.file_seen);
    cli_remote_mode_ended();
}

void test_in_the_remote_mode_the_far_tree_answers_an_ask_of_its_declarations(void)
{
    char user[256];
    char host[256];
    char imp[PATH_MAX_LEN];
    char tree[PATH_MAX_LEN];
    if (!far_host_named(user, host) ||
        (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, EMBED_SIZEOF(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE(
            "ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    char command[(PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                        .command = command, .err_msg = &err_msg),
                             why);
    // the far imp walks its tree as the first ask comes, which takes a while for a tree of this size
    DeclaredSeen seen = {0u, "remote_mode", 0};
    for (unsigned int wait = 0u; (seen.count == 0u) && (wait < 180u); wait += 1u)
    {
        (void)cli_remote_symbols_declarations(&(SymbolsQueryMaxCfg){
            .query = "cli_remote_mode_begun", .max = 8u, .each = declaration_seen, .context = &seen});
        if (seen.count == 0u)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 500u);
        }
    }
    cli_remote_mode_ended();
    TEST_ASSERT_GREATER_THAN_UINT_MESSAGE(0u, seen.count, "no declaration came from the far tree");
    TEST_ASSERT_TRUE(seen.file_seen);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_remote_mode[] = {
    "test_a_link_that_let_go_of_its_stream_is_joined_again",
    "test_a_lost_ssh_joins_again_once_its_moment_comes",
    "test_a_message_is_refused_where_the_mode_does_not_run",
    "test_a_message_past_every_place_of_the_ring_waits_for_room",
    "test_a_message_that_finds_the_link_busy_waits_for_the_next_turn",
    "test_a_message_whose_bytes_find_no_cell_waits_and_a_message_with_no_cell_is_refused",
    "test_a_mode_whose_thread_does_not_start_lets_every_part_go",
    "test_a_mode_with_no_program_or_folder_named_begins_without_them",
    "test_a_step_of_the_programs_alone_is_work",
    "test_a_turn_over_docker_while_joined_steps_no_ssh",
    "test_a_way_of_no_name_the_mode_knows_names_the_host_alone",
    "test_a_way_whose_address_finds_no_cell_after_its_words_did_gives_the_words_back",
    "test_a_way_with_no_room_for_its_words_says_so",
    "test_a_ways_command_past_its_room_or_a_program_that_does_not_start_fails_the_join",
    "test_a_write_after_the_pipe_ended_keeps_it_ended",
    "test_an_ssh_that_does_not_begin_reports_why",
    "test_an_ssh_with_no_home_for_its_key_or_a_link_that_does_not_begin_fails",
    "test_each_message_queued_goes_into_the_link_in_order_and_the_programs_learn_theirs",
    "test_the_bodies_of_the_link_go_to_their_parts_and_a_new_session_asks_for_the_tree",
    "test_the_messages_that_wait_as_the_mode_ends_go_back_unsent",
    "test_the_mode_on_this_machine_runs_the_far_imp_itself",
    "test_the_mode_over_docker_runs_the_ways_command",
    "test_the_mode_over_ssh_joins_asks_for_the_tree_and_links_the_programs",
    "test_the_modes_thread_turns_again_at_once_after_a_turn_that_worked",
    "test_the_modes_thread_turns_until_the_mode_ends",
    "test_the_ways_program_carries_the_link_on_its_pipes",
    EMBED_NULL};
static const char *const s_fixture_ssh[] = {
    "test_in_the_remote_mode_over_docker_a_program_runs_in_the_container_and_its_output_and_code_cross_the_link",
    "test_in_the_remote_mode_over_wsl_a_program_runs_in_the_distribution_and_its_output_and_code_cross_the_link",
    "test_in_the_remote_mode_the_far_tree_comes_whole_and_lists_each_folder",
    "test_in_the_remote_mode_the_far_tree_answers_an_ask_of_its_declarations", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_remote_mode))
    {
        remote_mode_set_up();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_remote_mode))
    {
        remote_mode_tear_down();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_tear_down();
    }
}
