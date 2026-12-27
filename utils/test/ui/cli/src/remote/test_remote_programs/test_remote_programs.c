// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_programs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_programs.c
#include "includes/base/job_ring/job_ring.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/remote/remote_internal.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The calls of the platform's parts, each a word after a space. Also the kinds of the messages that went into the
// link, and of those that went to the mode, each a number after a space
static char s_calls[1024];
static char s_sent_kinds[256];
static char s_given_kinds[256];

// `word` put after a space at the end of `log`
static void logged(char *log, unsigned long long cap, const char *word)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = log, .cap = cap});
    VerbaLinea line = {log, cap, at};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static void called(const char *word)
{
    logged(s_calls, EMBED_SIZEOF(s_calls), word);
}

// the number `kind` put after a space at the end of `log`
static void kind_logged(char *log, unsigned long long cap, unsigned int kind)
{
    char text[8];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_decimal(&line, kind, 1u);
    (void)mmgr_line_finish(&line);
    logged(log, cap, text);
}

// The link of the near end and of the far host. Each send into it answers `s_send_answer`, and it takes `s_room`
// bytes. It keeps the first four messages and their sizes
static CliRemoteLink s_link;
static unsigned int s_send_answer;
static unsigned long long s_room;
static unsigned char s_link_bytes[4][1024];
static unsigned long long s_link_sizes[4];
static unsigned int s_link_count;

static unsigned int link_sent_given(const CliRemoteCfg *args)
{
    kind_logged(s_sent_kinds, EMBED_SIZEOF(s_sent_kinds), args->bytes[0]);
    if (s_link_count < 4u)
    {
        const unsigned long long size = (args->size < 1024ULL) ? args->size : 1024ULL;
        memor.cpy(&(MemoriaCfg){.dst = s_link_bytes[s_link_count], .src = args->bytes, .bytes = size});
        s_link_sizes[s_link_count] = args->size;
        s_link_count += 1u;
    }
    return s_send_answer;
}

static unsigned long long link_room_given(const CliRemoteCfg *args)
{
    (void)args;
    return s_room;
}

static const CliRemoteNs s_test_link = {.sent = link_sent_given, .room = link_room_given};

// What the mode answers to a message from any thread, and the last such message with its size
static unsigned int s_mode_answer;
static unsigned char s_given[CLI_REMOTE_SMALL];
static unsigned long long s_given_size;

static unsigned int mode_sent_given(unsigned int channel, const unsigned char *bytes, unsigned long long size,
                                    VerbaLinea *err_msg)
{
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_PROGRAMS, channel);
    kind_logged(s_given_kinds, EMBED_SIZEOF(s_given_kinds), bytes[0]);
    const unsigned long long kept = (size < EMBED_SIZEOF(s_given)) ? size : EMBED_SIZEOF(s_given);
    memor.cpy(&(MemoriaCfg){.dst = s_given, .src = bytes, .bytes = kept});
    s_given_size = size;
    if (s_mode_answer != CLI_REMOTE_QUEUED)
    {
        mmgr_line_put(err_msg, "the mode runs no more");
    }
    return s_mode_answer;
}

// The pipes: each pair takes the next two ends from 100 on, and the pair numbered `s_pair_refused` fails. The count of
// pairs, and of ends closed
static unsigned long long s_next_end;
static unsigned int s_pairs;
static unsigned int s_pair_refused;
static unsigned int s_ends_closed;

static int pipe_pair_given(unsigned long long *read_end, unsigned long long *write_end, int write_unwaited)
{
    (void)write_unwaited;
    s_pairs += 1u;
    if (s_pairs == s_pair_refused)
    {
        return 0;
    }
    *read_end = s_next_end;
    *write_end = s_next_end + 1ULL;
    s_next_end += 2ULL;
    return 1;
}

static void pipe_closed_given(unsigned long long end)
{
    (void)end;
    s_ends_closed += 1u;
}

static void pipe_unwaited_given(unsigned long long end)
{
    (void)end;
    called("unwaited");
}

// what an offer to a pipe takes: `s_offer` bytes at most, and every byte where it is below 0. The last end offered
static long long s_offer;
static unsigned long long s_offered_end;

static long long pipe_offered_given(unsigned long long end, const void *bytes, unsigned long long size)
{
    (void)bytes;
    s_offered_end = end;
    return ((s_offer >= 0LL) && ((unsigned long long)s_offer > size)) ? (long long)size : s_offer;
}

// What a read of a program's output gives: `s_read_count` bytes at most, and whether it ended. The count of reads,
// and the room of the last
static unsigned long long s_read_count;
static int s_read_ended;
static unsigned int s_reads;
static unsigned long long s_read_room;

static unsigned long long read_ready_given(unsigned long long handle, void *piece, unsigned long long capacity,
                                           int *ended)
{
    (void)handle;
    s_reads += 1u;
    s_read_room = capacity;
    const unsigned long long count = (s_read_count < capacity) ? s_read_count : capacity;
    memor.set(&(MemoriaCfg){.dst = piece, .val = 'r', .bytes = count});
    *ended = s_read_ended;
    return count;
}

// Whether a far start runs, and the ends of errors and of input that it gives. What the start asked for: its words,
// its folder, its settings, its pipe of input, and the size of its terminal
static int s_program_starts;
static unsigned long long s_far_err;
static unsigned long long s_far_in;
static unsigned int s_seen_words;
static char s_seen_first[64];
static char s_seen_folder[64];
static unsigned int s_seen_settings;
static int s_seen_last_unset;
static int s_seen_piped;
static unsigned int s_seen_cols;
static unsigned int s_seen_rows;

// the start `start` kept, and the program's ends given where it runs: 1, or 0 with why given
static int start_seen(const PlatformStart *start, PlatformProgram *program)
{
    s_seen_words = 0u;
    while (start->words[s_seen_words] != EMBED_NULL)
    {
        s_seen_words += 1u;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_seen_first, .src = (s_seen_words > 0u) ? start->words[0] : "", .cap = EMBED_SIZEOF(s_seen_first)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_seen_folder,
                                         .src = (start->folder != EMBED_NULL) ? start->folder : "(none)",
                                         .cap = EMBED_SIZEOF(s_seen_folder)});
    s_seen_settings = start->setting_count;
    s_seen_last_unset = (start->setting_count > 0u) && (start->settings[start->setting_count - 1u].value == EMBED_NULL);
    s_seen_piped = start->input_piped;
    if (!s_program_starts)
    {
        mmgr_line_put(start->err_msg, "no such program");
        return 0;
    }
    program->process = 77ULL;
    program->out = 201ULL;
    program->err = s_far_err;
    program->in = s_far_in;
    return 1;
}

static int program_started_given(const PlatformStart *start, PlatformProgram *program)
{
    called("started");
    return start_seen(start, program);
}

static int program_terminal_given(const PlatformStart *start, unsigned int cols, unsigned int rows,
                                  PlatformProgram *program)
{
    called("terminal");
    s_seen_cols = cols;
    s_seen_rows = rows;
    return start_seen(start, program);
}

static void killed_given(const PlatformProgram *program)
{
    (void)program;
    called("killed");
}

static void group_killed_given(const PlatformProgram *program)
{
    (void)program;
    called("group-killed");
}

static int interrupted_given(const PlatformProgram *program)
{
    (void)program;
    called("interrupted");
    return 1;
}

static unsigned long long tree_stopped_given(PlatformProgram *program, unsigned long long grace, unsigned int code)
{
    (void)program;
    (void)grace;
    (void)code;
    called("tree-stopped");
    return 1ULL;
}

static void hung_up_given(const PlatformProgram *program)
{
    (void)program;
    called("hung-up");
}

static int terminal_sized_given(const PlatformProgram *program, unsigned int cols, unsigned int rows)
{
    (void)program;
    s_seen_cols = cols;
    s_seen_rows = rows;
    called("sized");
    return 1;
}

static void program_closed_given(PlatformProgram *program)
{
    (void)program;
    called("closed");
}

static void input_closed_given(PlatformProgram *program)
{
    (void)program;
    called("input-closed");
}

// whether a poll of a far program finds its end, and its code
static int s_polled;
static long long s_code;

static int polled_given(PlatformProgram *program, long long *code)
{
    (void)program;
    *code = s_code;
    return s_polled;
}

// The key and the code of the end that comes while a caller waits. The wait stands in for the mode's thread, which
// takes the end of the program from the link
static unsigned int s_wait_key;
static long long s_wait_code;

static void wait_seen_given(const WakeCtx *args)
{
    (void)args;
    called("waited");
    // an end: its kind 6, its key, no signal, and its code in eight bytes
    unsigned char end[14];
    end[0] = 6u;
    remote_number_put(&end[1], s_wait_key, 4u);
    end[5] = 0u;
    remote_number_put(&end[6], (unsigned long long)s_wait_code, 8u);
    cli_remote_programs_taken(end, EMBED_SIZEOF(end));
}

static const WakeNs s_test_wake = {.wake_all = system_calls_wake_all,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = wait_seen_given,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = system_calls_wake_wait_seen_for};

// What another thread does before a job of the ring of the states runs, EMBED_NULL for none. A case sets it to land a
// move of another thread between a find and a move of the call
static void (*s_before_job)(void (*run)(void *context), void *context);

static void job_ring_run_given(JobRing *ring, void (*run)(void *context), void *context)
{
    void (*const before)(void (*)(void *), void *) = s_before_job;
    if (before != EMBED_NULL)
    {
        before(run, context);
    }
    job_ring_run(ring, run, context);
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses one temporary cell of `s_refused_size` bytes, and each persistent cell
// of `s_persistent_refused` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;
static embed_word s_persistent_refused;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

static void *persistent_refused(embed_word size, const CellOwner *owner)
{
    return ((s_persistent_refused != 0u) && (size == s_persistent_refused))
               ? EMBED_NULL
               : pool_guard()->persistent_buf_alloc(size, owner);
}

// the source compiled here, with the test's link, mode, pipes, programs, wake, ring of the states and guard
#define g_platform_guard s_test_guard
#define cli_remote s_test_link
#define cli_remote_mode_sent mode_sent_given
#define platform_pipe_pair pipe_pair_given
#define platform_pipe_closed pipe_closed_given
#define platform_pipe_unwaited pipe_unwaited_given
#define platform_pipe_offered pipe_offered_given
#define platform_program_read_ready read_ready_given
#define platform_program_started program_started_given
#define platform_program_terminal program_terminal_given
#define platform_program_killed killed_given
#define platform_program_group_killed group_killed_given
#define platform_program_interrupted interrupted_given
#define platform_program_tree_stopped tree_stopped_given
#define platform_program_terminal_hung_up hung_up_given
#define platform_program_terminal_sized terminal_sized_given
#define platform_program_closed program_closed_given
#define platform_program_input_closed input_closed_given
#define platform_program_polled polled_given
#define wake_internal s_test_wake
#define job_ring_run job_ring_run_given
#include "ui/cli/src/remote/remote_programs.c"
#undef g_platform_guard
#undef cli_remote
#undef cli_remote_mode_sent
#undef platform_pipe_pair
#undef platform_pipe_closed
#undef platform_pipe_unwaited
#undef platform_pipe_offered
#undef platform_program_read_ready
#undef platform_program_started
#undef platform_program_terminal
#undef platform_program_killed
#undef platform_program_group_killed
#undef platform_program_interrupted
#undef platform_program_tree_stopped
#undef platform_program_terminal_hung_up
#undef platform_program_terminal_sized
#undef platform_program_closed
#undef platform_program_input_closed
#undef platform_program_polled
#undef wake_internal
#undef job_ring_run

// what a call says of why it failed
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// The start of each near case: its words, its folder and its settings, the last of them unset. Its input is a pipe
static const char *const s_words[] = {"make", "all", EMBED_NULL};
static const PlatformSetting s_settings[2] = {{"A", "1"}, {"B", EMBED_NULL}};
static PlatformStart s_start;
// the caller's program
static PlatformProgram s_program;
// the programs of the far host
static CliRemoteFarPrograms s_far;

// the start of the case begun, in a terminal where `terminal` is 1: what the start answers
static int started(int terminal)
{
    return cli_remote_program_started(&(CliRemoteProgramsCfg){
        .start = &s_start, .terminal = terminal, .cols = 80u, .rows = 24u, .program = &s_program, .err_msg = &s_err});
}

// the key of the caller's program
static unsigned int key_of(void)
{
    return (unsigned int)(s_program.id & 0x7FFFFFFFULL);
}

// the message of `kind` for `key`, which the mode's thread sent
static void went(unsigned int kind, unsigned int key)
{
    unsigned char bytes[PROGRAMS_HEAD];
    bytes[0] = (unsigned char)kind;
    remote_number_put(&bytes[1], key, 4u);
    cli_remote_programs_went(bytes, EMBED_SIZEOF(bytes));
}

// the message of `kind` for `key` with the `size` bytes of `fields`, which came to the near end
static void taken(unsigned int kind, unsigned int key, const char *fields, unsigned long long size)
{
    unsigned char bytes[64];
    bytes[0] = (unsigned char)kind;
    remote_number_put(&bytes[1], key, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &bytes[PROGRAMS_HEAD], .src = fields, .bytes = size});
    cli_remote_programs_taken(bytes, PROGRAMS_HEAD + size);
}

// the start of the case begun and gone, in a terminal where `terminal` is 1: its record
static RemoteNearProgram *running(int terminal)
{
    TEST_ASSERT_TRUE(started(terminal));
    went(PROGRAMS_START, key_of());
    RemoteNearProgram *const program = near_found(key_of(), NEAR_RUNNING);
    TEST_ASSERT_NOT_NULL(program);
    return program;
}

// the message of `kind` for `key` with the `size` bytes of `fields`, which came to the far host
static void far_taken(unsigned int kind, unsigned int key, const char *fields, unsigned long long size)
{
    unsigned char bytes[64];
    bytes[0] = (unsigned char)kind;
    remote_number_put(&bytes[1], key, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &bytes[PROGRAMS_HEAD], .src = fields, .bytes = size});
    cli_remote_far_taken(&s_far, &s_link, bytes, PROGRAMS_HEAD + size);
}

// the far start of `size` bytes of `fields` for the key 9, after its head
static void far_start_of(const char *fields, unsigned long long size)
{
    far_taken(PROGRAMS_START, 9u, fields, size);
}

// the start of the case sent from the near end, and the far host's run of it: its far program
static CliRemoteFarProgram *far_running(int terminal)
{
    TEST_ASSERT_TRUE(started(terminal));
    cli_remote_far_taken(&s_far, &s_link, s_given, s_given_size);
    CliRemoteFarProgram *const program = far_found(&s_far, key_of());
    TEST_ASSERT_NOT_NULL(program);
    return program;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_guard.persistent_buf_alloc = persistent_refused;
    s_refused_size = 0u;
    s_persistent_refused = 0u;
    s_calls[0] = '\0';
    s_sent_kinds[0] = '\0';
    s_given_kinds[0] = '\0';
    s_send_answer = CLI_REMOTE_QUEUED;
    s_room = 0ULL;
    s_link_count = 0u;
    s_mode_answer = CLI_REMOTE_QUEUED;
    s_given_size = 0ULL;
    s_next_end = 100ULL;
    s_pairs = 0u;
    s_pair_refused = 0u;
    s_ends_closed = 0u;
    s_offer = 0LL;
    s_offered_end = 0ULL;
    s_read_count = 0ULL;
    s_read_ended = 0;
    s_reads = 0u;
    s_read_room = 0ULL;
    s_program_starts = 1;
    s_far_err = 202ULL;
    s_far_in = 203ULL;
    s_seen_words = 0u;
    s_seen_cols = 0u;
    s_seen_rows = 0u;
    s_polled = 0;
    s_code = 0LL;
    s_wait_key = 0u;
    s_wait_code = 0LL;
    s_before_job = EMBED_NULL;
    s_start = (PlatformStart){.words = s_words, .folder = "/w", .settings = s_settings, .setting_count = 2u};
    s_start.input_piped = 1;
    memor.set(&(MemoriaCfg){.dst = &s_program, .val = 0, .bytes = EMBED_SIZEOF(s_program)});
    memor.set(&(MemoriaCfg){.dst = &s_far, .val = 0, .bytes = EMBED_SIZEOF(s_far)});
    s_err.at = 0ULL;
    s_why[0] = '\0';
    cli_remote_programs_linked(&(CliRemoteProgramsCfg){.link = &s_link});
}

void tearDown(void)
{
    s_before_job = EMBED_NULL;
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        if (s_near.programs[at].state != NEAR_FREE)
        {
            near_freed(&s_near.programs[at]);
        }
    }
    cli_remote_programs_linked(&(CliRemoteProgramsCfg){.link = EMBED_NULL});
    cli_unity_pool_emptied();
}

// ---- the near end ----

void test_the_programs_run_far_while_the_mode_has_a_link(void)
{
    TEST_ASSERT_TRUE(cli_remote_programs_on());
    TEST_ASSERT_TRUE(cli_remote_program_is(&(PlatformProgram){.id = CLI_REMOTE_PROGRAM_MARK | 5ULL}));
    TEST_ASSERT_FALSE(cli_remote_program_is(&(PlatformProgram){.id = 5ULL}));
    cli_remote_programs_linked(&(CliRemoteProgramsCfg){.link = EMBED_NULL});
    TEST_ASSERT_FALSE(cli_remote_programs_on());
}

void test_a_start_without_a_link_says_the_mode_has_none_and_gives_its_record_back(void)
{
    cli_remote_programs_linked(&(CliRemoteProgramsCfg){.link = EMBED_NULL});
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.remote-mode-no-link"), why_read());
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, s_near.programs[0].state);
    TEST_ASSERT_EQUAL_UINT(0u, s_pairs);
}

void test_a_start_with_every_record_taken_says_the_far_host_runs_no_more(void)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        s_near.programs[at].state = NEAR_RUNNING;
    }
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.far-host-runs-no"), why_read());
}

void test_a_start_sends_its_words_folder_and_settings_and_hands_over_the_pipes(void)
{
    TEST_ASSERT_TRUE(started(0));
    TEST_ASSERT_TRUE(cli_remote_program_is(&s_program));
    // the output's pair is 100 and 101, the errors' 102 and 103, and the input's 104 and 105
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_program.out);
    TEST_ASSERT_EQUAL_UINT64(102ULL, s_program.err);
    TEST_ASSERT_EQUAL_UINT64(105ULL, s_program.in);
    RemoteNearProgram *const program = near_found(key_of(), NEAR_RUNNING);
    TEST_ASSERT_NOT_NULL(program);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->out_read);
    TEST_ASSERT_EQUAL_UINT64(101ULL, program->out_write);
    TEST_ASSERT_EQUAL_UINT64(104ULL, program->in_read);
    TEST_ASSERT_FALSE(program->start_sent);
    TEST_ASSERT_EQUAL_STRING(" 1", s_given_kinds);
    // the head, the flags of a piped input, 80 columns and 24 rows, the folder, two words and two settings
    static const unsigned char after_key[] = {1u,  80u, 0u,  24u, 0u, '/', 'w', 0u, 2u,  'm', 'a', 'k', 'e', 0u,
                                              'a', 'l', 'l', 0u,  2u, 'A', 0u,  1u, '1', 0u,  'B', 0u,  0u,  0u};
    TEST_ASSERT_EQUAL_UINT64(PROGRAMS_HEAD + EMBED_SIZEOF(after_key), s_given_size);
    TEST_ASSERT_EQUAL_UINT(PROGRAMS_START, s_given[0]);
    TEST_ASSERT_EQUAL_UINT(key_of(), (unsigned int)remote_number_read(&s_given[1], 4u));
    TEST_ASSERT_EQUAL_MEMORY(after_key, &s_given[PROGRAMS_HEAD], EMBED_SIZEOF(after_key));
}

void test_a_terminal_start_makes_no_pipe_of_errors_and_sends_no_folder(void)
{
    s_start.folder = EMBED_NULL;
    s_start.setting_count = 0u;
    s_start.input_piped = 0;
    TEST_ASSERT_TRUE(started(1));
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_program.out);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.err);
    TEST_ASSERT_EQUAL_UINT64(103ULL, s_program.in);
    // the flags of a terminal, then the folder as an empty text
    TEST_ASSERT_EQUAL_UINT(2u, s_given[PROGRAMS_HEAD]);
    TEST_ASSERT_EQUAL_UINT(0u, s_given[PROGRAMS_HEAD + 5u]);
}

void test_a_start_whose_input_is_no_pipe_makes_no_pipe_of_input(void)
{
    s_start.input_piped = 0;
    TEST_ASSERT_TRUE(started(0));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.in);
    TEST_ASSERT_EQUAL_UINT(2u, s_pairs);
}

void test_a_start_whose_message_finds_no_cell_says_the_pipes_were_not_made(void)
{
    s_refused_size = CLI_REMOTE_SMALL;
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.pipes-not-created"), why_read());
    TEST_ASSERT_EQUAL_UINT(0u, s_pairs);
    TEST_ASSERT_EQUAL_STRING("", s_given_kinds);
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, s_near.programs[0].state);
}

void test_a_start_whose_kept_output_finds_no_cell_says_the_pipes_were_not_made(void)
{
    s_persistent_refused = 2ULL * CLI_REMOTE_HELD_OUTPUT;
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.pipes-not-created"), why_read());
    TEST_ASSERT_EQUAL_UINT(0u, s_pairs);
}

void test_a_start_whose_pipe_fails_closes_the_pipes_that_it_made(void)
{
    for (unsigned int refused = 1u; refused <= 3u; refused += 1u)
    {
        s_pairs = 0u;
        s_pair_refused = refused;
        s_ends_closed = 0u;
        s_err.at = 0ULL;
        TEST_ASSERT_FALSE(started(0));
        TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.pipes-not-created"), why_read());
        TEST_ASSERT_EQUAL_UINT(2u * (refused - 1u), s_ends_closed);
        TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.out);
    }
}

void test_a_start_of_too_many_words_says_it_is_too_long(void)
{
    static const char *words[PROGRAMS_WORDS_MAX + 1u];
    for (unsigned int at = 0u; at < PROGRAMS_WORDS_MAX; at += 1u)
    {
        words[at] = "w";
    }
    words[PROGRAMS_WORDS_MAX] = EMBED_NULL;
    s_start.words = words;
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.start-too-long"), why_read());
    // the six ends of the three pairs, which the record kept
    TEST_ASSERT_EQUAL_UINT(6u, s_ends_closed);
    TEST_ASSERT_EQUAL_STRING("", s_given_kinds);
}

void test_a_start_past_the_room_of_its_message_says_it_is_too_long(void)
{
    static char folder[CLI_REMOTE_SMALL + 16u];
    memor.set(&(MemoriaCfg){.dst = folder, .val = 'f', .bytes = EMBED_SIZEOF(folder) - 1u});
    folder[EMBED_SIZEOF(folder) - 1u] = '\0';
    s_start.folder = folder;
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.start-too-long"), why_read());
}

void test_a_start_of_too_many_settings_sends_none_of_them(void)
{
    static PlatformSetting settings[PROGRAMS_SETTINGS_MAX];
    s_start.settings = settings;
    s_start.setting_count = PROGRAMS_SETTINGS_MAX;
    TEST_ASSERT_TRUE(started(0));
    // the count of settings, the last byte after the two words
    TEST_ASSERT_EQUAL_UINT(0u, s_given[s_given_size - 1u]);
}

void test_a_start_that_the_mode_refuses_says_the_link_is_busy_and_closes_every_end(void)
{
    s_mode_answer = CLI_REMOTE_REFUSED;
    TEST_ASSERT_FALSE(started(0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-programs.link-busy"), why_read());
    TEST_ASSERT_EQUAL_UINT(6u, s_ends_closed);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.id);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.out);
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, s_near.programs[0].state);
}

void test_a_start_that_went_lets_the_steps_take_the_program(void)
{
    TEST_ASSERT_TRUE(started(0));
    RemoteNearProgram *const program = near_found(key_of(), NEAR_RUNNING);
    const unsigned char short_message[4] = {PROGRAMS_START, 0u, 0u, 0u};
    cli_remote_programs_went(short_message, EMBED_SIZEOF(short_message));
    went(PROGRAMS_INPUT, key_of());
    went(PROGRAMS_START, key_of() + 1u);
    TEST_ASSERT_FALSE(program->start_sent);
    went(PROGRAMS_START, key_of());
    TEST_ASSERT_TRUE(program->start_sent);
}

void test_a_close_that_went_gives_the_record_back(void)
{
    RemoteNearProgram *const program = running(0);
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(NEAR_CLOSING, program->state);
    const unsigned int key = EMBED_ATOMIC_LOAD(&program->key);
    went(PROGRAMS_CLOSE, key + 1u);
    TEST_ASSERT_EQUAL_UINT(NEAR_CLOSING, program->state);
    went(PROGRAMS_CLOSE, key);
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, program->state);
    TEST_ASSERT_NULL(program->held);
}

void test_output_that_came_goes_to_its_pipe_and_counts_toward_credit(void)
{
    RemoteNearProgram *const program = running(0);
    s_offer = 1LL << 40u;
    taken(PROGRAMS_OUTPUT, key_of(), "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(101ULL, s_offered_end);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->held_size[0]);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->taken_since_credit);
    taken(PROGRAMS_OUTPUT, key_of(), "\002de", 3ULL);
    TEST_ASSERT_EQUAL_UINT64(103ULL, s_offered_end);
    TEST_ASSERT_EQUAL_UINT64(5ULL, program->taken_since_credit);
}

void test_output_that_its_pipe_takes_not_now_waits_up_to_the_room_of_the_record(void)
{
    RemoteNearProgram *const program = running(0);
    taken(PROGRAMS_OUTPUT, key_of(), "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->held_size[0]);
    TEST_ASSERT_EQUAL_MEMORY("abc", program->held, 3u);
    s_offer = 1LL;
    taken(PROGRAMS_OUTPUT, key_of(), "\001d", 2ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->held_size[0]);
    TEST_ASSERT_EQUAL_MEMORY("bcd", program->held, 3u);
    s_offer = 0LL;
    program->held_size[0] = CLI_REMOTE_HELD_OUTPUT - 2ULL;
    taken(PROGRAMS_OUTPUT, key_of(), "\001efghi", 6ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT, program->held_size[0]);
    // a reader that closed its pipe takes every byte
    s_offer = -1LL;
    taken(PROGRAMS_OUTPUT, key_of(), "\001j", 2ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->held_size[0]);
}

void test_messages_for_no_program_or_one_whose_start_did_not_go_are_dropped(void)
{
    TEST_ASSERT_TRUE(started(0));
    RemoteNearProgram *const program = near_found(key_of(), NEAR_RUNNING);
    const unsigned char short_message[4] = {PROGRAMS_OUTPUT, 0u, 0u, 0u};
    cli_remote_programs_taken(short_message, EMBED_SIZEOF(short_message));
    taken(PROGRAMS_OUTPUT, key_of(), "\001abc", 4ULL);
    taken(PROGRAMS_OUTPUT, key_of() + 1u, "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->held_size[0]);
    went(PROGRAMS_START, key_of());
    // output with no stream, and a kind that the near end does not take
    taken(PROGRAMS_OUTPUT, key_of(), "", 0ULL);
    taken(PROGRAMS_SIZE, key_of(), "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->held_size[0]);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&program->ended));
}

void test_the_end_closes_the_write_ends_and_the_poll_reads_its_code(void)
{
    RemoteNearProgram *const program = running(0);
    long long code = 9LL;
    TEST_ASSERT_FALSE(cli_remote_program_polled(&(CliRemoteProgramsCfg){.program_read = &s_program, .code = &code}));
    TEST_ASSERT_EQUAL_INT64(0LL, code);
    // an end one byte short of its code
    taken(PROGRAMS_ENDED, key_of(), "\000\003\000\000\000\000\000\000", 8ULL);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&program->ended));
    taken(PROGRAMS_ENDED, key_of(), "\000\003\000\000\000\000\000\000\000", 9ULL);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&program->finished));
    TEST_ASSERT_EQUAL_UINT(2u, s_ends_closed);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->out_write);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->err_write);
    TEST_ASSERT_TRUE(cli_remote_program_polled(&(CliRemoteProgramsCfg){.program_read = &s_program, .code = &code}));
    TEST_ASSERT_EQUAL_INT64(3LL, code);
    // output after the end waits, as its pipe closed
    taken(PROGRAMS_OUTPUT, key_of(), "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->held_size[0]);
}

void test_a_signal_ends_a_terminal_program_with_minus_one(void)
{
    s_start.input_piped = 0;
    RemoteNearProgram *const program = running(1);
    taken(PROGRAMS_ENDED, key_of(), "\001\003\000\000\000\000\000\000\000", 9ULL);
    TEST_ASSERT_EQUAL_INT64(-1LL, program->code);
    // the terminal's program has the one write end of its output
    TEST_ASSERT_EQUAL_UINT(1u, s_ends_closed);
    // output of errors finds no pipe on a terminal, and waits
    taken(PROGRAMS_OUTPUT, key_of(), "\002ab", 3ULL);
    TEST_ASSERT_EQUAL_UINT64(2ULL, program->held_size[1]);
}

void test_the_end_waits_for_the_kept_output_of_either_stream(void)
{
    RemoteNearProgram *const program = running(0);
    program->held_size[0] = 2ULL;
    taken(PROGRAMS_ENDED, key_of(), "\000\000\000\000\000\000\000\000\000", 9ULL);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&program->finished));
    program->held_size[0] = 0ULL;
    program->held_size[1] = 1ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&program->finished));
    s_offer = 1LL << 40u;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&program->finished));
    // the next step finds the writes closed already
    s_ends_closed = 0u;
    (void)cli_remote_programs_step();
    TEST_ASSERT_EQUAL_UINT(0u, s_ends_closed);
}

void test_input_credit_that_came_adds_to_the_record(void)
{
    RemoteNearProgram *const program = running(0);
    taken(PROGRAMS_INPUT_CREDIT, key_of(), "\144\000\000", 3ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD, program->input_credit);
    taken(PROGRAMS_INPUT_CREDIT, key_of(), "\144\000\000\000", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD + 100ULL, program->input_credit);
}

void test_a_closed_program_still_takes_its_output_until_the_close_goes(void)
{
    RemoteNearProgram *const program = running(0);
    const unsigned int key = key_of();
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    taken(PROGRAMS_OUTPUT, key, "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->held_size[0]);
}

void test_a_fresh_session_ends_the_programs_that_ran_and_frees_the_closed(void)
{
    RemoteNearProgram *const ran = running(0);
    ran->held_size[0] = 5ULL;
    TEST_ASSERT_TRUE(started(0));
    RemoteNearProgram *const unsent = near_found(key_of(), NEAR_RUNNING);
    RemoteNearProgram *const ended = running(0);
    EMBED_ATOMIC_STORE(&ended->ended, 1u);
    ended->code = 4LL;
    RemoteNearProgram *const closing = running(0);
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    cli_remote_programs_fresh();
    TEST_ASSERT_EQUAL_INT64(-1LL, ran->code);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&ran->finished));
    TEST_ASSERT_EQUAL_UINT64(0ULL, ran->held_size[0]);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&unsent->ended));
    TEST_ASSERT_EQUAL_INT64(4LL, ended->code);
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, closing->state);
}

void test_a_step_without_a_link_or_a_cell_does_no_work(void)
{
    RemoteNearProgram *const program = running(0);
    s_offer = 1LL << 40u;
    program->held_size[0] = 1ULL;
    s_refused_size = EMBED_SIZEOF(CliRemoteProgramsStepCell);
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    s_refused_size = 0u;
    cli_remote_programs_linked(&(CliRemoteProgramsCfg){.link = EMBED_NULL});
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT64(1ULL, program->held_size[0]);
}

void test_a_step_gives_the_kept_output_and_sends_credit_past_a_quarter(void)
{
    // a record whose start did not go, which the step passes over
    TEST_ASSERT_TRUE(started(0));
    RemoteNearProgram *const program = running(0);
    s_offer = 1LL << 40u;
    program->held_size[0] = CLI_REMOTE_HELD_OUTPUT / 4u;
    s_send_answer = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_STRING(" 10", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT / 4u, program->taken_since_credit);
    s_send_answer = CLI_REMOTE_QUEUED;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_STRING(" 10 10", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->taken_since_credit);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_HELD_OUTPUT / 4u, (unsigned int)remote_number_read(&s_link_bytes[1][5], 4u));
}

void test_a_step_works_where_any_program_gave_output(void)
{
    RemoteNearProgram *const gave = running(0);
    RemoteNearProgram *const idle = running(0);
    s_offer = 1LL << 40u;
    gave->held_size[0] = 1ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT64(0ULL, gave->held_size[0]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, idle->taken_since_credit);
}

void test_a_step_on_a_closed_program_sends_no_credit_and_reads_no_input(void)
{
    RemoteNearProgram *const program = running(0);
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    program->taken_since_credit = CLI_REMOTE_HELD_OUTPUT;
    s_room = 1ULL << 20u;
    s_read_count = 10ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_STRING("", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
}

void test_a_step_sends_the_input_as_far_as_the_credit_reaches_and_then_its_end(void)
{
    RemoteNearProgram *const program = running(0);
    s_room = 1ULL << 20u;
    s_read_count = 10ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_STRING(" 3", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD - 10ULL, program->input_credit);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD - PROGRAMS_HEAD - 1ULL, s_read_room);
    TEST_ASSERT_EQUAL_UINT64(PROGRAMS_HEAD + 11ULL, s_link_sizes[0]);
    // more credit than the piece holds, and the read takes the piece's room
    taken(PROGRAMS_INPUT_CREDIT, key_of(), "\000\100\000\000", 4ULL);
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD, s_read_room);
    // input that ends with bytes still read sends no end yet
    s_read_ended = 1;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_FALSE(program->input_ended);
    s_read_count = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_programs_step());
    TEST_ASSERT_TRUE(program->input_ended);
    TEST_ASSERT_EQUAL_STRING(" 3 3 3 4", s_sent_kinds);
    s_reads = 0u;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
}

void test_a_step_whose_input_the_link_takes_not_now_keeps_its_credit(void)
{
    RemoteNearProgram *const program = running(0);
    s_room = 1ULL << 20u;
    s_read_count = 10ULL;
    s_send_answer = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD, program->input_credit);
    s_read_count = 0ULL;
    s_read_ended = 1;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_FALSE(program->input_ended);
}

void test_a_step_reads_no_input_past_the_reach_of_the_link_or_the_credit(void)
{
    RemoteNearProgram *const program = running(0);
    s_read_count = 10ULL;
    s_room = PROGRAMS_HEAD + 1ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    s_room = 1ULL << 20u;
    program->input_credit = PROGRAMS_HEAD + 1ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
}

void test_a_step_reads_no_input_of_a_program_whose_input_is_no_pipe(void)
{
    s_start.input_piped = 0;
    (void)running(0);
    s_room = 1ULL << 20u;
    s_read_count = 10ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_programs_step());
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
}

void test_a_poll_of_no_program_says_it_ended_with_minus_one(void)
{
    long long code = 0LL;
    const PlatformProgram none = {.id = CLI_REMOTE_PROGRAM_MARK | 999ULL};
    TEST_ASSERT_TRUE(cli_remote_program_polled(&(CliRemoteProgramsCfg){.program_read = &none, .code = &code}));
    TEST_ASSERT_EQUAL_INT64(-1LL, code);
}

void test_a_wait_sleeps_until_the_end_comes(void)
{
    (void)running(0);
    s_wait_key = key_of();
    s_wait_code = 7LL;
    TEST_ASSERT_EQUAL_INT64(7LL, cli_remote_program_waited(&(CliRemoteProgramsCfg){.program_read = &s_program}));
    TEST_ASSERT_EQUAL_STRING(" waited", s_calls);
    TEST_ASSERT_EQUAL_INT64(7LL, cli_remote_program_waited(&(CliRemoteProgramsCfg){.program_read = &s_program}));
    TEST_ASSERT_EQUAL_STRING(" waited", s_calls);
}

void test_a_signal_goes_to_a_running_program_alone(void)
{
    RemoteNearProgram *const program = running(0);
    cli_remote_program_signalled(&(CliRemoteProgramsCfg){.program_read = &s_program, .signal = CLI_REMOTE_INTERRUPT});
    TEST_ASSERT_EQUAL_STRING(" 1 7", s_given_kinds);
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_INTERRUPT, s_given[PROGRAMS_HEAD]);
    EMBED_ATOMIC_STORE(&program->ended, 1u);
    cli_remote_program_signalled(&(CliRemoteProgramsCfg){.program_read = &s_program, .signal = CLI_REMOTE_KILL});
    const PlatformProgram none = {.id = CLI_REMOTE_PROGRAM_MARK | 999ULL};
    cli_remote_program_signalled(&(CliRemoteProgramsCfg){.program_read = &none, .signal = CLI_REMOTE_KILL});
    TEST_ASSERT_EQUAL_STRING(" 1 7", s_given_kinds);
}

void test_a_new_size_goes_to_a_running_program_where_the_mode_takes_it(void)
{
    (void)running(1);
    TEST_ASSERT_TRUE(
        cli_remote_program_sized(&(CliRemoteProgramsCfg){.program_read = &s_program, .cols = 300u, .rows = 40u}));
    TEST_ASSERT_EQUAL_UINT(PROGRAMS_SIZE, s_given[0]);
    TEST_ASSERT_EQUAL_UINT(300u, (unsigned int)remote_number_read(&s_given[PROGRAMS_HEAD], 2u));
    TEST_ASSERT_EQUAL_UINT(40u, (unsigned int)remote_number_read(&s_given[PROGRAMS_HEAD + 2u], 2u));
    s_mode_answer = CLI_REMOTE_REFUSED;
    TEST_ASSERT_FALSE(cli_remote_program_sized(&(CliRemoteProgramsCfg){.program_read = &s_program}));
    const PlatformProgram none = {.id = CLI_REMOTE_PROGRAM_MARK | 999ULL};
    TEST_ASSERT_FALSE(cli_remote_program_sized(&(CliRemoteProgramsCfg){.program_read = &none}));
}

void test_a_close_of_the_input_closes_the_callers_end_once(void)
{
    (void)running(0);
    cli_remote_program_input_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.in);
    TEST_ASSERT_EQUAL_UINT(1u, s_ends_closed);
    cli_remote_program_input_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(1u, s_ends_closed);
}

void test_a_close_sends_the_close_and_closes_the_callers_ends(void)
{
    RemoteNearProgram *const program = running(0);
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(3u, s_ends_closed);
    TEST_ASSERT_EQUAL_UINT(NEAR_CLOSING, program->state);
    TEST_ASSERT_EQUAL_STRING(" 1 9", s_given_kinds);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_program.id);
}

void test_a_close_that_the_mode_refuses_gives_the_record_back_at_once(void)
{
    RemoteNearProgram *const program = running(0);
    s_mode_answer = CLI_REMOTE_REFUSED;
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, program->state);
    TEST_ASSERT_EQUAL_UINT(6u, s_ends_closed);
}

void test_a_close_of_no_program_closes_the_ends_and_sends_nothing(void)
{
    s_program = (PlatformProgram){.id = CLI_REMOTE_PROGRAM_MARK | 999ULL, .out = 7ULL};
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(1u, s_ends_closed);
    TEST_ASSERT_EQUAL_STRING("", s_given_kinds);
}

// another thread's close of the record, which lands between the call's find and its move
static void closed_first(void (*run)(void *context), void *context)
{
    RemoteStateJob *const job = context;
    if ((run == near_state_moved_job) && (job->from == NEAR_RUNNING))
    {
        s_before_job = EMBED_NULL;
        job->program->state = NEAR_CLOSING;
    }
}

void test_a_close_after_another_threads_close_sends_no_second_close(void)
{
    RemoteNearProgram *const program = running(0);
    s_before_job = closed_first;
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_STRING(" 1", s_given_kinds);
    TEST_ASSERT_EQUAL_UINT(NEAR_CLOSING, program->state);
}

// A fresh session on the mode's thread, which frees the closed record between the refused close and the call's move.
// Its free comes first, and the call frees the record no more
static void fresh_first(void (*run)(void *context), void *context)
{
    const RemoteStateJob *const job = context;
    if ((run == near_state_moved_job) && (job->from == NEAR_CLOSING))
    {
        s_before_job = EMBED_NULL;
        cli_remote_programs_fresh();
    }
}

void test_a_refused_close_after_a_fresh_session_freed_the_record_frees_it_no_more(void)
{
    RemoteNearProgram *const program = running(0);
    s_mode_answer = CLI_REMOTE_REFUSED;
    s_before_job = fresh_first;
    cli_remote_program_closed(&(CliRemoteProgramsCfg){.program = &s_program});
    TEST_ASSERT_EQUAL_UINT(NEAR_FREE, program->state);
    TEST_ASSERT_EQUAL_UINT(6u, s_ends_closed);
}

// ---- the far host ----

void test_a_start_from_the_near_end_runs_on_the_far_host(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    TEST_ASSERT_EQUAL_STRING(" started unwaited", s_calls);
    TEST_ASSERT_EQUAL_UINT(2u, s_seen_words);
    TEST_ASSERT_EQUAL_STRING("make", s_seen_first);
    TEST_ASSERT_EQUAL_STRING("/w", s_seen_folder);
    TEST_ASSERT_EQUAL_UINT(2u, s_seen_settings);
    TEST_ASSERT_TRUE(s_seen_last_unset);
    TEST_ASSERT_TRUE(s_seen_piped);
    TEST_ASSERT_FALSE(program->terminal);
    TEST_ASSERT_FALSE(program->err_done);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT, program->credit);
}

void test_a_terminal_start_runs_in_a_terminal_of_its_size(void)
{
    s_start.folder = "";
    s_start.input_piped = 0;
    s_far_in = 0ULL;
    CliRemoteFarProgram *const program = far_running(1);
    TEST_ASSERT_EQUAL_STRING(" terminal", s_calls);
    TEST_ASSERT_EQUAL_UINT(80u, s_seen_cols);
    TEST_ASSERT_EQUAL_UINT(24u, s_seen_rows);
    TEST_ASSERT_EQUAL_STRING("(none)", s_seen_folder);
    TEST_ASSERT_TRUE(program->terminal);
    TEST_ASSERT_TRUE(program->err_done);
}

void test_a_far_program_with_no_pipe_of_errors_has_its_errors_done(void)
{
    s_far_err = 0ULL;
    TEST_ASSERT_TRUE(far_running(0)->err_done);
}

void test_a_start_that_the_far_host_cannot_run_ends_with_127_and_its_reason(void)
{
    s_program_starts = 0;
    TEST_ASSERT_TRUE(started(0));
    cli_remote_far_taken(&s_far, &s_link, s_given, s_given_size);
    TEST_ASSERT_NULL(far_found(&s_far, key_of()));
    TEST_ASSERT_EQUAL_STRING(" 5 6", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(2u, s_link_bytes[0][PROGRAMS_HEAD]);
    TEST_ASSERT_EQUAL_MEMORY("no such program\n", &s_link_bytes[0][PROGRAMS_HEAD + 1u], 16u);
    TEST_ASSERT_EQUAL_UINT(127u, (unsigned int)remote_number_read(&s_link_bytes[1][PROGRAMS_HEAD + 1u], 8u));
}

// the reason of the first refusal that went into the link, ended
static const char *refusal_read(void)
{
    s_link_bytes[0][s_link_sizes[0]] = '\0';
    return (const char *)&s_link_bytes[0][PROGRAMS_HEAD + 1u];
}

// the reason `key` of the catalog with its line end
static const char *with_end(const char *key)
{
    static char text[ERR_MSG_MAX_LEN + 2u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, command_line_message(key));
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    return text;
}

void test_a_start_too_short_or_past_the_programs_of_the_host_says_the_host_is_busy(void)
{
    far_start_of("\000\000\000\000", 4ULL);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.host-busy"), refusal_read());
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        s_far.programs[at].used = 1;
        s_far.programs[at].key = 1000u + at;
    }
    s_link_count = 0u;
    TEST_ASSERT_TRUE(started(0));
    cli_remote_far_taken(&s_far, &s_link, s_given, s_given_size);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.host-busy"), refusal_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_start_that_breaks_the_protocol_says_so(void)
{
    // flags, sizes and an empty folder, with no count of words after it
    far_start_of("\000\000\000\000\000\000", 6ULL);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.start-breaks-protocol"), refusal_read());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_start_whose_word_has_no_end_breaks_the_protocol(void)
{
    // an empty folder, two words of which the second has no 0, and a count of settings that it lacks
    far_start_of("\000\000\000\000\000\000\002a\000b", 10ULL);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.start-breaks-protocol"), refusal_read());
}

void test_a_start_whose_folder_has_no_end_breaks_the_protocol(void)
{
    far_start_of("\000\000\000\000\000/w", 7ULL);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.start-breaks-protocol"), refusal_read());
}

void test_a_start_whose_settings_stop_short_breaks_the_protocol(void)
{
    // one word, and two settings counted of which one came, its value cut off after its flag
    far_start_of("\000\000\000\000\000\000\001x\000\002n\000\001", 13ULL);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.start-breaks-protocol"), refusal_read());
    s_link_count = 0u;
    // one setting counted, whose name ends the start
    far_start_of("\000\000\000\000\000\000\001x\000\001n\000", 12ULL);
    TEST_ASSERT_EQUAL_STRING(" started unwaited", s_calls);
    TEST_ASSERT_EQUAL_UINT(1u, s_seen_settings);
    TEST_ASSERT_TRUE(s_seen_last_unset);
}

void test_a_start_of_more_settings_than_the_host_reads_breaks_the_protocol(void)
{
    // one word, and 70 settings counted, each named n with the value v
    static char fields[16u + (70u * 5u)];
    VerbaLinea line = {fields, EMBED_SIZEOF(fields), 0ULL};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        mmgr_line_ch(&line, '\0');
    }
    mmgr_line_ch(&line, '\001');
    mmgr_line_put(&line, "x");
    mmgr_line_ch(&line, '\0');
    mmgr_line_ch(&line, (char)70);
    for (unsigned int at = 0u; at < 70u; at += 1u)
    {
        mmgr_line_put(&line, "n");
        mmgr_line_ch(&line, '\0');
        mmgr_line_ch(&line, '\001');
        mmgr_line_put(&line, "v");
        mmgr_line_ch(&line, '\0');
    }
    unsigned char bytes[PROGRAMS_HEAD + EMBED_SIZEOF(fields)];
    bytes[0] = PROGRAMS_START;
    remote_number_put(&bytes[1], 9u, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &bytes[PROGRAMS_HEAD], .src = fields, .bytes = line.at});
    cli_remote_far_taken(&s_far, &s_link, bytes, PROGRAMS_HEAD + line.at);
    TEST_ASSERT_EQUAL_STRING(with_end("remote-programs.start-breaks-protocol"), refusal_read());
}

void test_messages_for_no_far_program_or_too_short_are_dropped(void)
{
    const unsigned char short_message[4] = {PROGRAMS_CLOSE, 0u, 0u, 0u};
    cli_remote_far_taken(&s_far, &s_link, short_message, EMBED_SIZEOF(short_message));
    far_taken(PROGRAMS_CLOSE, 999u, "", 0ULL);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_input_that_came_waits_up_to_the_room_of_the_far_program(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    far_taken(PROGRAMS_INPUT, key_of(), "\000abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->input_size);
    TEST_ASSERT_EQUAL_MEMORY("abc", program->input, 3u);
    // input with a stream and no byte
    far_taken(PROGRAMS_INPUT, key_of(), "\000", 1ULL);
    TEST_ASSERT_EQUAL_UINT64(3ULL, program->input_size);
    program->input_size = CLI_REMOTE_INPUT_HELD - 1ULL;
    far_taken(PROGRAMS_INPUT, key_of(), "\000abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_INPUT_HELD, program->input_size);
    far_taken(PROGRAMS_INPUT_END, key_of(), "", 0ULL);
    TEST_ASSERT_TRUE(program->input_closed);
}

void test_output_credit_that_came_adds_to_the_far_program(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    far_taken(PROGRAMS_OUTPUT_CREDIT, key_of(), "\012\000\000", 3ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT, program->credit);
    far_taken(PROGRAMS_OUTPUT_CREDIT, key_of(), "\012\000\000\000", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT + 10ULL, program->credit);
    // a kind that the far host does not take
    far_taken(PROGRAMS_OUTPUT, key_of(), "\001abc", 4ULL);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT + 10ULL, program->credit);
}

void test_each_signal_reaches_the_far_program_while_it_runs(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    s_calls[0] = '\0';
    far_taken(PROGRAMS_SIGNAL, key_of(), "", 0ULL);
    for (unsigned int signal = CLI_REMOTE_KILL; signal <= (CLI_REMOTE_HANG_UP + 1u); signal += 1u)
    {
        const char fields[1] = {(char)signal};
        far_taken(PROGRAMS_SIGNAL, key_of(), fields, 1ULL);
    }
    TEST_ASSERT_EQUAL_STRING(" killed group-killed interrupted tree-stopped hung-up", s_calls);
    program->ended = 1;
    far_taken(PROGRAMS_SIGNAL, key_of(), "\001", 1ULL);
    TEST_ASSERT_EQUAL_STRING(" killed group-killed interrupted tree-stopped hung-up", s_calls);
}

void test_a_new_size_reaches_the_terminal_of_the_far_program(void)
{
    (void)far_running(1);
    s_calls[0] = '\0';
    far_taken(PROGRAMS_SIZE, key_of(), "\144\000\050", 3ULL);
    far_taken(PROGRAMS_SIZE, key_of(), "\144\000\050\000", 4ULL);
    TEST_ASSERT_EQUAL_STRING(" sized", s_calls);
    TEST_ASSERT_EQUAL_UINT(100u, s_seen_cols);
    TEST_ASSERT_EQUAL_UINT(40u, s_seen_rows);
}

void test_a_close_kills_a_far_program_that_runs_and_frees_its_place(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    s_calls[0] = '\0';
    far_taken(PROGRAMS_CLOSE, key_of(), "", 0ULL);
    TEST_ASSERT_EQUAL_STRING(" killed closed", s_calls);
    TEST_ASSERT_FALSE(program->used);
    CliRemoteFarProgram *const ended = far_running(0);
    ended->ended = 1;
    s_calls[0] = '\0';
    far_taken(PROGRAMS_CLOSE, key_of(), "", 0ULL);
    TEST_ASSERT_EQUAL_STRING(" closed", s_calls);
}

void test_a_far_step_sends_the_output_of_both_streams_as_far_as_the_credit_reaches(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    s_room = 1ULL << 20u;
    s_read_count = 10ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_STRING(" 5 5", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(1u, s_link_bytes[0][PROGRAMS_HEAD]);
    TEST_ASSERT_EQUAL_UINT(2u, s_link_bytes[1][PROGRAMS_HEAD]);
    TEST_ASSERT_EQUAL_UINT64(PROGRAMS_PIECE, s_read_room);
    TEST_ASSERT_EQUAL_UINT64(CLI_REMOTE_HELD_OUTPUT - 20ULL, program->credit);
    program->credit = 100ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_far_step(&s_far, &s_link));
    // the room of the errors' read, after the output took 10 bytes of the credit
    TEST_ASSERT_EQUAL_UINT64(90ULL - PROGRAMS_HEAD - 1ULL, s_read_room);
    // a link that takes the output not now keeps the credit
    s_send_answer = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_UINT64(80ULL, program->credit);
}

void test_a_far_step_reads_no_output_past_the_reach_or_without_a_cell(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    s_read_count = 10ULL;
    s_room = PROGRAMS_HEAD + 1ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    s_room = 1ULL << 20u;
    program->credit = PROGRAMS_HEAD + 1ULL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    program->credit = CLI_REMOTE_HELD_OUTPUT;
    s_refused_size = EMBED_SIZEOF(CliFarOutputSentCell);
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
}

void test_a_far_stream_at_its_end_sends_no_more_and_then_the_end_goes(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    s_room = 1ULL << 20u;
    s_read_ended = 1;
    s_polled = 1;
    s_code = 3LL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_TRUE(program->out_done);
    TEST_ASSERT_TRUE(program->err_done);
    TEST_ASSERT_TRUE(program->ended);
    TEST_ASSERT_EQUAL_STRING(" 6", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(0u, s_link_bytes[0][PROGRAMS_HEAD]);
    TEST_ASSERT_EQUAL_UINT(3u, (unsigned int)remote_number_read(&s_link_bytes[0][PROGRAMS_HEAD + 1u], 8u));
    // an ended program takes no more steps
    s_reads = 0u;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
}

void test_a_far_end_by_a_signal_says_so_and_waits_for_the_room_of_the_link(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    // the output at its end and the errors not yet, and then both with no end polled
    program->out_done = 1;
    s_polled = 1;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    s_polled = 0;
    program->err_done = 1;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_STRING("", s_sent_kinds);
    s_polled = 1;
    s_code = -9LL;
    s_send_answer = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_FALSE(program->ended);
    TEST_ASSERT_EQUAL_UINT(1u, s_link_bytes[0][PROGRAMS_HEAD]);
}

void test_a_far_step_writes_the_kept_input_and_gives_its_credit_back(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    memor.cpy(&(MemoriaCfg){.dst = program->input, .src = "abcdefghij", .bytes = 10u});
    program->input_size = 10ULL;
    s_offer = 4LL;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_UINT64(6ULL, program->input_size);
    TEST_ASSERT_EQUAL_MEMORY("efghij", program->input, 6u);
    TEST_ASSERT_EQUAL_STRING(" 11", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(4u, (unsigned int)remote_number_read(&s_link_bytes[0][PROGRAMS_HEAD], 4u));
    s_offer = 0LL;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    // a program that closed its input takes every byte
    s_offer = -1LL;
    s_send_answer = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(0, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_UINT64(0ULL, program->input_size);
}

void test_a_far_step_sends_the_credit_and_the_end_in_one_step(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    program->out_done = 1;
    program->err_done = 1;
    program->input_size = 2ULL;
    s_offer = 2LL;
    s_polled = 1;
    TEST_ASSERT_EQUAL_INT(1, cli_remote_far_step(&s_far, &s_link));
    TEST_ASSERT_EQUAL_STRING(" 11 6", s_sent_kinds);
    TEST_ASSERT_TRUE(program->ended);
}

void test_a_far_step_closes_the_input_once_its_end_came_and_its_bytes_went(void)
{
    CliRemoteFarProgram *const program = far_running(0);
    program->input_closed = 1;
    program->input_size = 1ULL;
    (void)cli_remote_far_step(&s_far, &s_link);
    TEST_ASSERT_FALSE(program->input_shut);
    s_offer = 1LL;
    s_calls[0] = '\0';
    (void)cli_remote_far_step(&s_far, &s_link);
    (void)cli_remote_far_step(&s_far, &s_link);
    TEST_ASSERT_EQUAL_STRING(" input-closed", s_calls);
    TEST_ASSERT_TRUE(program->input_shut);
}

void test_the_end_of_a_session_kills_the_far_programs_that_run(void)
{
    (void)far_running(0);
    CliRemoteFarProgram *const ended = far_running(0);
    ended->ended = 1;
    s_calls[0] = '\0';
    cli_remote_far_ended(&s_far);
    TEST_ASSERT_EQUAL_STRING(" killed closed closed", s_calls);
    TEST_ASSERT_FALSE(s_far.programs[0].used);
    TEST_ASSERT_FALSE(s_far.programs[1].used);
}
