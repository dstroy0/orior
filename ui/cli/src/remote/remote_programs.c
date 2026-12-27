// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_programs.c: the programs of the remote mode. The near end hands each caller the ends of pipes of this process
// and moves the bytes between them and the link. The far host runs each program and moves its bytes between it and the
// link (remote_programs.h)
#include "remote_programs.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/text/messages/messages.h"
#include "remote_internal.h"
#include "remote_mode.h"

// The kinds of message of the channel: a start, input, the end of input, output, and the end of a program. Then come
// a signal, a size, a close, more credit for output, and more credit for input
#define PROGRAMS_START 1u
#define PROGRAMS_INPUT 3u
#define PROGRAMS_INPUT_END 4u
#define PROGRAMS_OUTPUT 5u
#define PROGRAMS_ENDED 6u
#define PROGRAMS_SIGNAL 7u
#define PROGRAMS_SIZE 8u
#define PROGRAMS_CLOSE 9u
#define PROGRAMS_OUTPUT_CREDIT 10u
#define PROGRAMS_INPUT_CREDIT 11u

// the bytes of a message's head: its kind and its key
#define PROGRAMS_HEAD 5ULL
// the most words and settings of a start, and the bytes of output that one message carries at most
#define PROGRAMS_WORDS_MAX 256u
#define PROGRAMS_SETTINGS_MAX 64u
#define PROGRAMS_PIECE (32u << 10u)

// The states of a near program's record. A start holds the record in `NEAR_STARTING`. A record whose caller closed it,
// with its close on the way, is in `NEAR_CLOSING`. The thread that frees a record holds it in `NEAR_FREEING`
#define NEAR_FREE 0u
#define NEAR_STARTING 1u
#define NEAR_RUNNING 2u
#define NEAR_CLOSING 3u
#define NEAR_FREEING 4u

// One program of the near end. It holds the state of its record, its key, whether the far host ended it, and whether
// its end and its writes are whole. Then its code, whether its start went, and the ends of its pipes, the caller's
// and its own. Then come the output that its pipes kept back, by stream, the credit that went to the far host, and
// the input's credit.
//
// The start writes the record before the move to `NEAR_RUNNING`. Then the mode's thread alone reads and writes its
// pipes, its kept output and its credits. Only a job of the ring of the states reads and writes the state
typedef struct
{
    embed_u32 state;
    embed_atomic_u32 key;
    embed_atomic_u32 ended;
    embed_atomic_u32 finished;
    long long code;
    int start_sent;
    int has_err;
    int has_in;
    unsigned long long out_read;
    unsigned long long out_write;
    unsigned long long err_read;
    unsigned long long err_write;
    unsigned long long in_read;
    unsigned long long in_write;
    int writes_closed;
    int input_ended;
    unsigned char *held;
    unsigned long long held_size[2];
    unsigned long long taken_since_credit;
    unsigned long long input_credit;
} RemoteNearProgram;

// The near end: its link, as the integer of its address, the next key, and its programs. Then the turnstiles that
// every find and use of a record passes through. Last, the wake that moves as a program finishes or its record goes
static struct
{
    embed_atomic_word link;
    embed_atomic_u32 next_key;
    RemoteNearProgram programs[CLI_REMOTE_PROGRAMS_MAX];
    EmbedTurnstiles turnstiles;
    Wake finished;
} s_near = {.finished = WAKE_INIT};

// the pass of this thread through the turnstiles of the records begun, at the address of a local of its caller
static unsigned int near_entered(const void *address)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    return EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_near.turnstiles,
                      (embed_atomic_uptr_value)(embed_word)address);
}

// the pass at `place` through the turnstiles of the records ended
static void near_left(unsigned int place)
{
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_near.turnstiles, place);
}

// the link of the near end, EMBED_NULL where the mode has none
static CliRemoteLink *near_link(void)
{
    // the atomic word holds the integer of the link's address
    return (CliRemoteLink *)(embed_word)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                                   .word = &s_near.link);
}

void cli_remote_programs_linked(const CliRemoteProgramsCfg *args)
{
    // the atomic word holds the integer of the link's address
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_near.link,
               .value = (embed_atomic_word_value)(embed_word)args->link);
}

int cli_remote_programs_on(void)
{
    return near_link() != EMBED_NULL;
}

int cli_remote_program_is(const PlatformProgram *program)
{
    return (program->id & CLI_REMOTE_PROGRAM_MARK) != 0ULL;
}

// the jobs of the states of the records, on a claim and job ring of their own
static JobRing s_state_jobs = JOB_RING_INIT(s_state_jobs);

// One job on the states of the records: the record, and the key that a find looks for. Then the state that a move or
// a find expects, and the state that a move or a set writes. Last, whether the move landed, and the state of a read
typedef struct
{
    RemoteNearProgram *program;
    unsigned int key;
    embed_u32 from;
    embed_u32 to;
    int moved;
    embed_u32 state;
} RemoteStateJob;

// the state of the job's record read into the job
static void near_state_read_job(void *context)
{
    RemoteStateJob *const job = context;
    job->state = job->program->state;
}

// the state of the job's record set to the job's `to`
static void near_state_set_job(void *context)
{
    const RemoteStateJob *const job = context;
    job->program->state = job->to;
}

// the state of the job's record moved from `from` to `to`, and whether it was `from` put in the job
static void near_state_moved_job(void *context)
{
    RemoteStateJob *const job = context;
    job->moved = (job->program->state == job->from);
    if (job->moved)
    {
        job->program->state = job->to;
    }
}

// the first record in the state `from` with the key `key` put in the job, EMBED_NULL where none is
static void near_found_job(void *context)
{
    RemoteStateJob *const job = context;
    job->program = EMBED_NULL;
    for (unsigned int at = 0u; (at < CLI_REMOTE_PROGRAMS_MAX) && (job->program == EMBED_NULL); at += 1u)
    {
        RemoteNearProgram *const program = &s_near.programs[at];
        if ((program->state == job->from) && (EMBED_ATOMIC_LOAD(&program->key) == job->key))
        {
            job->program = program;
        }
    }
}

// the first free record moved to `NEAR_STARTING` and put in the job, EMBED_NULL where none is free
static void near_taken_job(void *context)
{
    RemoteStateJob *const job = context;
    job->program = EMBED_NULL;
    for (unsigned int at = 0u; (at < CLI_REMOTE_PROGRAMS_MAX) && (job->program == EMBED_NULL); at += 1u)
    {
        if (s_near.programs[at].state == NEAR_FREE)
        {
            s_near.programs[at].state = NEAR_STARTING;
            job->program = &s_near.programs[at];
        }
    }
}

// the state of the record `program`
static embed_u32 near_state(RemoteNearProgram *program)
{
    RemoteStateJob job = {program, 0u, 0u, 0u, 0, 0u};
    job_ring_run(&s_state_jobs, near_state_read_job, &job);
    return job.state;
}

// the state of the record `program` set to `to`
static void near_state_set(RemoteNearProgram *program, embed_u32 to)
{
    RemoteStateJob job = {program, 0u, 0u, to, 0, 0u};
    job_ring_run(&s_state_jobs, near_state_set_job, &job);
}

// the state of the record `program` moved from `from` to `to`: 1, or 0 where it was not `from`
static int near_state_moved(RemoteNearProgram *program, embed_u32 from, embed_u32 to)
{
    RemoteStateJob job = {program, 0u, from, to, 0, 0u};
    job_ring_run(&s_state_jobs, near_state_moved_job, &job);
    return job.moved;
}

// the program of the near end with `key` whose record is in the state `state`, or EMBED_NULL where none is
static RemoteNearProgram *near_found(unsigned int key, embed_u32 state)
{
    RemoteStateJob job = {EMBED_NULL, key, state, 0u, 0, 0u};
    job_ring_run(&s_state_jobs, near_found_job, &job);
    return job.program;
}

// the program of `key` that the mode's thread steps: running or closing, with its start sent. EMBED_NULL where none is
static RemoteNearProgram *near_stepped(unsigned int key)
{
    RemoteNearProgram *const running = near_found(key, NEAR_RUNNING);
    RemoteNearProgram *const program = (running != EMBED_NULL) ? running : near_found(key, NEAR_CLOSING);
    return ((program != EMBED_NULL) && program->start_sent) ? program : EMBED_NULL;
}

// The message of `kind` for the program `key` sent with the `size` bytes of `fields`: 1, or 0 where the link takes it
// not now. The mode's thread alone sends into the link
static int message_sent(CliRemoteLink *link, unsigned int kind, unsigned int key, const unsigned char *fields,
                        unsigned long long size)
{
    unsigned char head[PROGRAMS_HEAD + 16u];
    // Each caller gives nine bytes of fields at most, and the test of their room never passes. The coverage report
    // drops it
    if (size > 16ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {                 // GCOVR_EXCL_START
        return 0;
    } // GCOVR_EXCL_STOP
    // a kind of message, below 256
    head[0] = (unsigned char)kind;
    remote_number_put(&head[1], key, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &head[PROGRAMS_HEAD], .src = fields, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_PROGRAMS, .bytes = head,
                      .size = PROGRAMS_HEAD + size, .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
}

// The message of `kind` for the program `key`, its head and then `size` bytes of `bytes`, built in `room` and sent: 1,
// or 0 where the link takes it not now. The mode's thread alone makes the call, and so it alone reads `room`
static int message_bytes_sent(CliRemoteLink *link, unsigned int kind, unsigned int key, unsigned int stream,
                              const unsigned char *bytes, unsigned long long size)
{
    unsigned char room_read[PROGRAMS_HEAD + 1u + PROGRAMS_PIECE];
    // A read gives at most the room that it asks for (platform_program_read_ready), and no caller asks past
    // PROGRAMS_PIECE. A refusal holds QUERY_LINE_MAX_LEN bytes at most. The test never passes, and the coverage report
    // drops it
    if (size > PROGRAMS_PIECE) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {                          // GCOVR_EXCL_START
        return 0;
    } // GCOVR_EXCL_STOP
    // a kind of message and a stream, each below 256
    room_read[0] = (unsigned char)kind;
    remote_number_put(&room_read[1], key, 4u);
    room_read[PROGRAMS_HEAD] = (unsigned char)stream;
    memor.cpy(&(MemoriaCfg){.dst = &room_read[PROGRAMS_HEAD + 1u], .src = bytes, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_PROGRAMS, .bytes = room_read,
                      .size = PROGRAMS_HEAD + 1ULL + size, .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
}

// the text `text` put in the start's message after the bytes before it, with its 0
static void start_text_put(VerbaLinea *line, const char *text)
{
    mmgr_line_put(line, (text != EMBED_NULL) ? text : "");
    mmgr_line_ch(line, '\0');
}

// The program's pipes and its cell of kept output given back, and its place freed. The caller took the record into
// `NEAR_FREEING`, or holds it in `NEAR_STARTING`, outside any pass. The passes that may use it drain first
static void near_freed(RemoteNearProgram *program)
{
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_near.turnstiles);
    const unsigned long long ends[6] = {program->out_read,  program->out_write, program->err_read,
                                        program->err_write, program->in_read,   program->in_write};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (ends[at] != 0ULL)
        {
            platform_pipe_closed(ends[at]);
        }
    }
    g_platform_guard->buf_release(program->held, g_remote_owner);
    // every member after the state is zero, and the move to free gives the record back last
    memor.set(&(MemoriaCfg){.dst = (unsigned char *)program + EMBED_OFFSETOF(RemoteNearProgram, key),
                            .val = 0,
                            .bytes = EMBED_SIZEOF(*program) - EMBED_OFFSETOF(RemoteNearProgram, key)});
    near_state_set(program, NEAR_FREE);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_near.finished);
}

// the record `program` freed where the caller's move from closing takes it. Thus one thread alone frees it
static void near_close_freed(RemoteNearProgram *program)
{
    if (near_state_moved(program, NEAR_CLOSING, NEAR_FREEING))
    {
        near_freed(program);
    }
}

int cli_remote_program_started(const CliRemoteProgramsCfg *args)
{
    const PlatformStart *const start = args->start;
    RemoteStateJob taken = {EMBED_NULL, 0u, 0u, 0u, 0, 0u};
    job_ring_run(&s_state_jobs, near_taken_job, &taken);
    RemoteNearProgram *const program = taken.program;
    if ((program == EMBED_NULL) || (near_link() == EMBED_NULL))
    {
        if (program != EMBED_NULL)
        {
            near_freed(program);
        }
        mmgr_line_put(args->err_msg, (program == EMBED_NULL)
                                         ? command_line_message("remote-programs.far-host-runs-no")
                                         : command_line_message("remote-programs.remote-mode-no-link"));
        return 0;
    }
    // the message of the start, in a cell of the call's own: its flags, its size, its folder, its words and settings
    char *const s_message = g_platform_guard->temporary_buf_alloc(CLI_REMOTE_SMALL, g_remote_owner);
    // the key of the next start, below 2^31
    EMBED_ATOMIC_STORE(&program->key, EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg,
                                                 .word = &s_near.next_key, .value = 1u) &
                                          0x7FFFFFFFu);
    const unsigned int key = EMBED_ATOMIC_LOAD(&program->key);
    program->has_err = !args->terminal;
    program->has_in = args->terminal || start->input_piped;
    program->input_credit = CLI_REMOTE_INPUT_HELD;
    // the kept output lives with the program, two streams of it
    program->held = g_platform_guard->persistent_buf_alloc(2ULL * CLI_REMOTE_HELD_OUTPUT, g_remote_owner);
    int made = (s_message != EMBED_NULL) && (program->held != EMBED_NULL) &&
               platform_pipe_pair(&program->out_read, &program->out_write, 1);
    made = made && (!program->has_err || platform_pipe_pair(&program->err_read, &program->err_write, 1));
    made = made && (!program->has_in || platform_pipe_pair(&program->in_read, &program->in_write, 0));
    VerbaLinea line = {s_message, (s_message != EMBED_NULL) ? CLI_REMOTE_SMALL : 0ULL, 0ULL};
    mmgr_line_ch(&line, (char)PROGRAMS_START);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        mmgr_line_ch(&line, (char)((key >> (8u * at)) & 0xFFu));
    }
    // the flags: the input piped, then the terminal; and the terminal's columns and rows in two bytes each
    mmgr_line_ch(&line, (char)((start->input_piped ? 1u : 0u) | (args->terminal ? 2u : 0u)));
    const unsigned int sizes[2] = {args->cols, args->rows};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        mmgr_line_ch(&line, (char)(sizes[at] & 0xFFu));
        mmgr_line_ch(&line, (char)((sizes[at] >> 8u) & 0xFFu));
    }
    start_text_put(&line, start->folder);
    unsigned int words = 0u;
    while ((start->words[words] != EMBED_NULL) && (words < PROGRAMS_WORDS_MAX))
    {
        words += 1u;
    }
    mmgr_line_ch(&line, (char)words);
    for (unsigned int at = 0u; at < words; at += 1u)
    {
        start_text_put(&line, start->words[at]);
    }
    const unsigned int settings = (start->setting_count < PROGRAMS_SETTINGS_MAX) ? start->setting_count : 0u;
    mmgr_line_ch(&line, (char)settings);
    for (unsigned int at = 0u; at < settings; at += 1u)
    {
        start_text_put(&line, start->settings[at].name);
        mmgr_line_ch(&line, (start->settings[at].value != EMBED_NULL) ? 1 : 0);
        start_text_put(&line, start->settings[at].value);
    }
    char why[128];
    VerbaLinea refused = {why, EMBED_SIZEOF(why), 0ULL};
    const int whole = mmgr_line_ok(&line) && (words < PROGRAMS_WORDS_MAX);
    PlatformProgram *const out = args->program;
    memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = EMBED_SIZEOF(*out)});
    if (made && whole)
    {
        out->id = CLI_REMOTE_PROGRAM_MARK | key;
        out->out = program->out_read;
        out->err = program->err_read;
        out->in = program->in_write;
        // the caller owns its ends from now on, and the program keeps only its own
        program->out_read = 0ULL;
        program->err_read = 0ULL;
        program->in_write = 0ULL;
        // the record runs before its start goes on the ring, so that the mode's thread finds it as the start goes
        near_state_set(program, NEAR_RUNNING);
    }
    const int sent = made && whole &&
                     (cli_remote_mode_sent(CLI_REMOTE_PROGRAMS, (const unsigned char *)s_message, line.at, &refused) ==
                      CLI_REMOTE_QUEUED);
    g_platform_guard->buf_release(s_message, g_remote_owner);
    if (!sent)
    {
        // no start went, and so the mode's thread touches none of the record
        const unsigned long long ends[3] = {out->out, out->err, out->in};
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            if (ends[at] != 0ULL)
            {
                platform_pipe_closed(ends[at]);
            }
        }
        memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = EMBED_SIZEOF(*out)});
        near_freed(program);
        mmgr_line_put(args->err_msg, !made    ? command_line_message("remote-programs.pipes-not-created")
                                     : !whole ? command_line_message("remote-programs.start-too-long")
                                              : command_line_message("remote-programs.link-busy"));
        return 0;
    }
    return 1;
}

void cli_remote_programs_went(const unsigned char *bytes, unsigned long long size)
{
    if (size < PROGRAMS_HEAD)
    {
        return;
    }
    // a key of four bytes
    const unsigned int key = (unsigned int)remote_number_read(&bytes[1], 4u);
    const unsigned int place = near_entered(&key);
    RemoteNearProgram *const started = (bytes[0] == PROGRAMS_START) ? near_found(key, NEAR_RUNNING) : EMBED_NULL;
    if (started != EMBED_NULL)
    {
        started->start_sent = 1;
    }
    RemoteNearProgram *const closed = (bytes[0] == PROGRAMS_CLOSE) ? near_found(key, NEAR_CLOSING) : EMBED_NULL;
    near_left(place);
    // the free comes after the pass, as its drain waits out every pass
    if (closed != EMBED_NULL)
    {
        near_close_freed(closed);
    }
}

// The program's own write ends closed, once the far host ended it and its pipes took every kept byte. The caller then
// reads the ends of its pipes. The store of the finish comes after the code and the close
static void near_writes_closed(RemoteNearProgram *program)
{
    if ((EMBED_ATOMIC_LOAD(&program->ended) == 0u) || program->writes_closed || (program->held_size[0] != 0ULL) ||
        (program->held_size[1] != 0ULL))
    {
        return;
    }
    platform_pipe_closed(program->out_write);
    program->out_write = 0ULL;
    if (program->err_write != 0ULL)
    {
        platform_pipe_closed(program->err_write);
        program->err_write = 0ULL;
    }
    program->writes_closed = 1;
    EMBED_ATOMIC_STORE(&program->finished, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_near.finished);
}

// The kept output of `stream` given to its pipe, as far as the pipe takes it now. A pipe whose reader closed it takes
// every byte, which goes nowhere. The count taken, which credit gives back
static unsigned long long near_held_given(RemoteNearProgram *program, unsigned int stream)
{
    unsigned char *const held = &program->held[stream * CLI_REMOTE_HELD_OUTPUT];
    const unsigned long long end = (stream == 0u) ? program->out_write : program->err_write;
    const unsigned long long size = program->held_size[stream];
    if ((size == 0ULL) || (end == 0ULL))
    {
        return 0ULL;
    }
    const long long took = platform_pipe_offered(end, held, size);
    // a count of at most `size`, or all of it where the reader closed the pipe
    const unsigned long long taken = (took < 0LL) ? size : (unsigned long long)took;
    memor.move_down(&(MemoriaCfg){.dst = held, .src = &held[taken], .bytes = size - taken});
    program->held_size[stream] -= taken;
    return taken;
}

void cli_remote_programs_taken(const unsigned char *bytes, unsigned long long size)
{
    if (size < PROGRAMS_HEAD)
    {
        return;
    }
    // a key of four bytes
    const unsigned int key = (unsigned int)remote_number_read(&bytes[1], 4u);
    const unsigned int place = near_entered(&key);
    RemoteNearProgram *const program = near_stepped(key);
    const unsigned int kind = (program != EMBED_NULL) ? bytes[0] : 0u;
    if ((kind == PROGRAMS_OUTPUT) && (size > PROGRAMS_HEAD))
    {
        const unsigned int stream = (bytes[PROGRAMS_HEAD] == 2u) ? 1u : 0u;
        const unsigned long long count = size - PROGRAMS_HEAD - 1ULL;
        const unsigned long long room = CLI_REMOTE_HELD_OUTPUT - program->held_size[stream];
        const unsigned long long retained = (count < room) ? count : room;
        memor.cpy(&(MemoriaCfg){.dst = &program->held[(stream * CLI_REMOTE_HELD_OUTPUT) + program->held_size[stream]],
                                .src = &bytes[PROGRAMS_HEAD + 1u],
                                .bytes = retained});
        program->held_size[stream] += retained;
        program->taken_since_credit += near_held_given(program, stream);
    }
    else if ((kind == PROGRAMS_ENDED) && (size >= (PROGRAMS_HEAD + 9ULL)))
    {
        const int signaled = bytes[PROGRAMS_HEAD] != 0u;
        // the code of an end, which the far host sent as eight bytes of a long long
        const long long code = (long long)remote_number_read(&bytes[PROGRAMS_HEAD + 1u], 8u);
        program->code = signaled ? -1LL : code;
        EMBED_ATOMIC_STORE(&program->ended, 1u);
        near_writes_closed(program);
    }
    else if ((kind == PROGRAMS_INPUT_CREDIT) && (size >= (PROGRAMS_HEAD + 4ULL)))
    {
        program->input_credit += remote_number_read(&bytes[PROGRAMS_HEAD], 4u);
    }
    near_left(place);
}

void cli_remote_programs_fresh(void)
{
    // A program whose start went ends with -1, its kept output let go. The call frees a program whose caller closed
    // it, as its close goes to no far host. The mode's thread calls this, or the end of the mode once its thread ended
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        RemoteNearProgram *const program = &s_near.programs[at];
        const unsigned int place = near_entered(&at);
        const embed_u32 state = near_state(program);
        if ((state == NEAR_RUNNING) && program->start_sent && (EMBED_ATOMIC_LOAD(&program->ended) == 0u))
        {
            program->code = -1LL;
            EMBED_ATOMIC_STORE(&program->ended, 1u);
            program->held_size[0] = 0ULL;
            program->held_size[1] = 0ULL;
            near_writes_closed(program);
        }
        near_left(place);
        // the free comes after the pass, as its drain waits out every pass
        if (state == NEAR_CLOSING)
        {
            near_close_freed(program);
        }
    }
}

// What one call of cli_remote_programs_step works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned char piece[CLI_REMOTE_INPUT_HELD];
} CliRemoteProgramsStepCell;

// cli_remote_programs_step, working in `cell`
static int cli_remote_programs_step_with(CliRemoteProgramsStepCell *cell)
{
    CliRemoteLink *const link = near_link();
    if (link == EMBED_NULL)
    {
        return 0;
    }
    int worked = 0;
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        RemoteNearProgram *const program = &s_near.programs[at];
        // each step on a record runs inside a pass, which a free of the record drains
        const unsigned int place = near_entered(&at);
        const embed_u32 state = near_state(program);
        if (((state != NEAR_RUNNING) && (state != NEAR_CLOSING)) || !program->start_sent)
        {
            near_left(place);
            continue;
        }
        const unsigned long long given = near_held_given(program, 0u) + near_held_given(program, 1u);
        program->taken_since_credit += given;
        worked = worked || (given > 0ULL);
        unsigned char credit[4];
        remote_number_put(credit, program->taken_since_credit, 4u);
        const unsigned int key = EMBED_ATOMIC_LOAD(&program->key);
        if ((state == NEAR_RUNNING) && (program->taken_since_credit >= (CLI_REMOTE_HELD_OUTPUT / 4u)) &&
            message_sent(link, PROGRAMS_OUTPUT_CREDIT, key, credit, 4ULL))
        {
            program->taken_since_credit = 0ULL;
        }
        near_writes_closed(program);
        // the caller's input, as far as the far host's credit and the link's room reach
        const unsigned long long room = EMBED_CALL(cli_remote.room, CliRemoteCfg, .link = link);
        const unsigned long long reach = (program->input_credit < room) ? program->input_credit : room;
        if ((state == NEAR_RUNNING) && program->has_in && !program->input_ended && (reach > (PROGRAMS_HEAD + 1ULL)))
        {
            const unsigned long long capacity = reach - PROGRAMS_HEAD - 1ULL;
            int ended = 0;
            const unsigned long long got = platform_program_read_ready(
                program->in_read, cell->piece,
                (capacity < EMBED_SIZEOF(cell->piece)) ? capacity : EMBED_SIZEOF(cell->piece), &ended);
            if ((got > 0ULL) && message_bytes_sent(link, PROGRAMS_INPUT, key, 0u, cell->piece, got))
            {
                program->input_credit -= got;
                worked = 1;
            }
            if (ended && (got == 0ULL) && message_sent(link, PROGRAMS_INPUT_END, key, EMBED_NULL, 0ULL))
            {
                program->input_ended = 1;
                worked = 1;
            }
        }
        near_left(place);
    }
    return worked;
}

int cli_remote_programs_step(void)
{
    CliRemoteProgramsStepCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_remote_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_remote_programs_step_with(cell);
    g_platform_guard->buf_release(cell, g_remote_owner);
    return done;
}

// the running near program of the caller's `program`, or EMBED_NULL where none is
static RemoteNearProgram *near_of(const PlatformProgram *program)
{
    // a key of a remote program, below 2^31
    return near_found((unsigned int)(program->id & 0x7FFFFFFFULL), NEAR_RUNNING);
}

// The message of `kind` for the program `key` with the `size` bytes of `fields`, pushed on the outbound ring. It goes
// from the caller's thread: 1, or 0 where the mode does not take it
static int message_given(unsigned int kind, unsigned int key, const unsigned char *fields, unsigned long long size)
{
    unsigned char head[PROGRAMS_HEAD + 16u];
    // Each caller gives four bytes of fields at most, and the test of their room never passes. The coverage report
    // drops it
    if (size > 16ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {                 // GCOVR_EXCL_START
        return 0;
    } // GCOVR_EXCL_STOP
    // a kind of message, below 256
    head[0] = (unsigned char)kind;
    remote_number_put(&head[1], key, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &head[PROGRAMS_HEAD], .src = fields, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return cli_remote_mode_sent(CLI_REMOTE_PROGRAMS, head, PROGRAMS_HEAD + size, &err_msg) == CLI_REMOTE_QUEUED;
}

int cli_remote_program_polled(const CliRemoteProgramsCfg *args)
{
    // the code goes before the store of the finish. Thus the read of a finish gives the code. One pass holds the find
    // and the read
    const unsigned int place = near_entered(&args);
    const RemoteNearProgram *const program = near_of(args->program_read);
    const int finished = (program == EMBED_NULL) || (EMBED_ATOMIC_LOAD(&program->finished) != 0u);
    *args->code = (program == EMBED_NULL) ? -1LL : (finished ? program->code : 0LL);
    near_left(place);
    return finished;
}

long long cli_remote_program_waited(const CliRemoteProgramsCfg *args)
{
    long long code = 0LL;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_near.finished);
        if (EMBED_CALL(cli_remote_program_polled, CliRemoteProgramsCfg, .program_read = args->program_read,
                       .code = &code))
        {
            return code;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_near.finished, .seen = seen);
    }
}

void cli_remote_program_signalled(const CliRemoteProgramsCfg *args)
{
    // the find and the reads of the record run inside one pass, and the message goes after it
    const unsigned int place = near_entered(&args);
    const RemoteNearProgram *const program = near_of(args->program_read);
    const int running = (program != EMBED_NULL) && (EMBED_ATOMIC_LOAD(&program->ended) == 0u);
    const unsigned int key = (program != EMBED_NULL) ? EMBED_ATOMIC_LOAD(&program->key) : 0u;
    near_left(place);
    // a signal of the protocol, below 256
    const unsigned char signal = (unsigned char)args->signal;
    if (running)
    {
        (void)message_given(PROGRAMS_SIGNAL, key, &signal, 1ULL);
    }
}

int cli_remote_program_sized(const CliRemoteProgramsCfg *args)
{
    // the find and the read of the key run inside one pass, and the message goes after it
    const unsigned int place = near_entered(&args);
    const RemoteNearProgram *const program = near_of(args->program_read);
    const unsigned int key = (program != EMBED_NULL) ? EMBED_ATOMIC_LOAD(&program->key) : 0u;
    near_left(place);
    unsigned char sizes[4];
    remote_number_put(sizes, args->cols, 2u);
    remote_number_put(&sizes[2], args->rows, 2u);
    return (program != EMBED_NULL) && message_given(PROGRAMS_SIZE, key, sizes, 4ULL);
}

void cli_remote_program_input_closed(const CliRemoteProgramsCfg *args)
{
    PlatformProgram *const out = args->program;
    if (out->in != 0ULL)
    {
        // the caller's end of the input closed, which the step reads as the input's end
        platform_pipe_closed(out->in);
        out->in = 0ULL;
    }
}

void cli_remote_program_closed(const CliRemoteProgramsCfg *args)
{
    PlatformProgram *const out = args->program;
    const unsigned long long ends[3] = {out->out, out->err, out->in};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (ends[at] != 0ULL)
        {
            platform_pipe_closed(ends[at]);
        }
    }
    // The record moves from running to closing as one job of the ring of the states, and its close goes on the ring.
    // The mode's thread frees it as the close goes. Where the mode takes no close, this thread frees it. The find and
    // the move run inside one pass, and the free, where one follows, after it
    const unsigned int place = near_entered(&args);
    RemoteNearProgram *const program = near_of(out);
    const int closing = (program != EMBED_NULL) && near_state_moved(program, NEAR_RUNNING, NEAR_CLOSING);
    const unsigned int key = closing ? EMBED_ATOMIC_LOAD(&program->key) : 0u;
    near_left(place);
    if (closing)
    {
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_near.finished);
    }
    if (closing && !message_given(PROGRAMS_CLOSE, key, EMBED_NULL, 0ULL))
    {
        near_close_freed(program);
    }
    memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = EMBED_SIZEOF(*out)});
}

// ---- the far host ----

// the far program of `key` in `far`, or EMBED_NULL where none has it
static CliRemoteFarProgram *far_found(CliRemoteFarPrograms *far, unsigned int key)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        if (far->programs[at].used && (far->programs[at].key == key))
        {
            return &far->programs[at];
        }
    }
    return EMBED_NULL;
}

// The next text of a start read at `at` of `size` bytes: the text [BORROWS], `at` past its 0. EMBED_NULL where the
// start ends before a 0
static const char *start_text_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at)
{
    if (*at >= size)
    {
        return EMBED_NULL;
    }
    const void *const end = memor.chr(&(MemoriaCfg){.src = &bytes[*at], .val = 0, .bytes = size - *at});
    if (end == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const char *const text = (const char *)&bytes[*at];
    // the 0 lies within the start
    *at = (unsigned long long)((const unsigned char *)end - bytes) + 1ULL;
    return text;
}

// The end of a far program that did not start: its reason on its errors and the code 127
static void far_refused(CliRemoteLink *link, unsigned int key, const char *why, unsigned long long size)
{
    (void)message_bytes_sent(link, PROGRAMS_OUTPUT, key, 2u, (const unsigned char *)why, size);
    unsigned char ended[9] = {0};
    remote_number_put(&ended[1], 127ULL, 8u);
    (void)message_sent(link, PROGRAMS_ENDED, key, ended, EMBED_SIZEOF(ended));
}

// a start of the near end read and run, in a terminal where its flags ask for one
static void far_started(CliRemoteFarPrograms *far, CliRemoteLink *link, unsigned int key, const unsigned char *bytes,
                        unsigned long long size)
{
    CliRemoteFarProgram *program = EMBED_NULL;
    for (unsigned int at = 0u; (program == EMBED_NULL) && (at < CLI_REMOTE_PROGRAMS_MAX); at += 1u)
    {
        program = far->programs[at].used ? EMBED_NULL : &far->programs[at];
    }
    if ((program == EMBED_NULL) || (size < (PROGRAMS_HEAD + 6ULL)))
    {
        // the refusal from the catalog, with the line end that the near host reads it to
        char full[ERR_MSG_MAX_LEN];
        VerbaLinea full_line = {full, EMBED_SIZEOF(full), 0ULL};
        mmgr_line_put(&full_line, command_line_message("remote-programs.host-busy"));
        mmgr_line_ch(&full_line, '\n');
        far_refused(link, key, full, mmgr_line_finish(&full_line));
        return;
    }
    const unsigned int flags = bytes[PROGRAMS_HEAD];
    // the terminal's columns and rows, each two bytes
    const unsigned int cols = (unsigned int)remote_number_read(&bytes[PROGRAMS_HEAD + 1u], 2u);
    const unsigned int rows = (unsigned int)remote_number_read(&bytes[PROGRAMS_HEAD + 3u], 2u);
    unsigned long long at = PROGRAMS_HEAD + 5ULL;
    const char *const folder = start_text_read(bytes, size, &at);
    const char *words[PROGRAMS_WORDS_MAX + 1u];
    const unsigned int word_count = (at < size) ? bytes[at] : 0u;
    at += 1ULL;
    unsigned int words_read = 0u;
    while ((words_read < word_count) && (words_read < PROGRAMS_WORDS_MAX))
    {
        words[words_read] = start_text_read(bytes, size, &at);
        words_read += (words[words_read] != EMBED_NULL) ? 1u : PROGRAMS_WORDS_MAX;
    }
    words[(words_read < PROGRAMS_WORDS_MAX) ? words_read : 0u] = EMBED_NULL;
    PlatformSetting settings[PROGRAMS_SETTINGS_MAX];
    const unsigned int setting_count = (at < size) ? bytes[at] : 0u;
    at += 1ULL;
    unsigned int settings_read = 0u;
    while ((settings_read < setting_count) && (settings_read < PROGRAMS_SETTINGS_MAX) && (at < size))
    {
        const char *const name = start_text_read(bytes, size, &at);
        const int valued = (at < size) && (bytes[at] != 0u);
        at += 1ULL;
        const char *const value = start_text_read(bytes, size, &at);
        settings[settings_read] = (PlatformSetting){name, valued ? value : EMBED_NULL};
        settings_read += (name != EMBED_NULL) ? 1u : PROGRAMS_SETTINGS_MAX;
    }
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    memor.set(&(MemoriaCfg){.dst = program, .val = 0, .bytes = EMBED_SIZEOF(*program)});
    const int whole = (words_read == word_count) && (word_count > 0u) && (settings_read == setting_count);
    const PlatformStart start = {.words = words,
                                 .folder = ((folder != EMBED_NULL) && (folder[0] != '\0')) ? folder : EMBED_NULL,
                                 .settings = settings,
                                 .setting_count = settings_read,
                                 .input_piped = (flags & 1u) != 0u,
                                 .err_msg = &err_msg};
    const int terminal = (flags & 2u) != 0u;
    const int started = whole && (terminal ? platform_program_terminal(&start, cols, rows, &program->program)
                                           : platform_program_started(&start, &program->program));
    if (!started)
    {
        mmgr_line_put(&err_msg, whole ? "" : command_line_message("remote-programs.start-breaks-protocol"));
        mmgr_line_ch(&err_msg, '\n');
        far_refused(link, key, why, err_msg.at);
        return;
    }
    program->used = 1;
    program->key = key;
    program->terminal = terminal;
    program->credit = CLI_REMOTE_HELD_OUTPUT;
    program->err_done = terminal || (program->program.err == 0ULL);
    if (program->program.in != 0ULL)
    {
        platform_pipe_unwaited(program->program.in);
    }
}

void cli_remote_far_taken(CliRemoteFarPrograms *far, CliRemoteLink *link, const unsigned char *bytes,
                          unsigned long long size)
{
    if (size < PROGRAMS_HEAD)
    {
        return;
    }
    const unsigned int kind = bytes[0];
    // a key of four bytes
    const unsigned int key = (unsigned int)remote_number_read(&bytes[1], 4u);
    if (kind == PROGRAMS_START)
    {
        far_started(far, link, key, bytes, size);
        return;
    }
    CliRemoteFarProgram *const program = far_found(far, key);
    if (program == EMBED_NULL)
    {
        return;
    }
    if ((kind == PROGRAMS_INPUT) && (size > (PROGRAMS_HEAD + 1ULL)))
    {
        const unsigned long long count = size - PROGRAMS_HEAD - 1ULL;
        const unsigned long long room = CLI_REMOTE_INPUT_HELD - program->input_size;
        const unsigned long long retained = (count < room) ? count : room;
        memor.cpy(&(MemoriaCfg){
            .dst = &program->input[program->input_size], .src = &bytes[PROGRAMS_HEAD + 1u], .bytes = retained});
        program->input_size += retained;
    }
    else if (kind == PROGRAMS_INPUT_END)
    {
        program->input_closed = 1;
    }
    else if ((kind == PROGRAMS_OUTPUT_CREDIT) && (size >= (PROGRAMS_HEAD + 4ULL)))
    {
        program->credit += remote_number_read(&bytes[PROGRAMS_HEAD], 4u);
    }
    else if ((kind == PROGRAMS_SIGNAL) && (size > PROGRAMS_HEAD) && !program->ended)
    {
        const unsigned int signal = bytes[PROGRAMS_HEAD];
        if (signal == CLI_REMOTE_KILL)
        {
            platform_program_killed(&program->program);
        }
        else if (signal == CLI_REMOTE_GROUP_KILL)
        {
            platform_program_group_killed(&program->program);
        }
        else if (signal == CLI_REMOTE_INTERRUPT)
        {
            (void)platform_program_interrupted(&program->program);
        }
        else if (signal == CLI_REMOTE_TREE_STOP)
        {
            (void)platform_program_tree_stopped(&program->program, 2000000ULL, 1u);
        }
        else if (signal == CLI_REMOTE_HANG_UP)
        {
            platform_program_terminal_hung_up(&program->program);
        }
    }
    else if ((kind == PROGRAMS_SIZE) && (size >= (PROGRAMS_HEAD + 4ULL)))
    {
        // the columns and the rows, each two bytes
        (void)platform_program_terminal_sized(&program->program,
                                              (unsigned int)remote_number_read(&bytes[PROGRAMS_HEAD], 2u),
                                              (unsigned int)remote_number_read(&bytes[PROGRAMS_HEAD + 2u], 2u));
    }
    else if (kind == PROGRAMS_CLOSE)
    {
        if (!program->ended)
        {
            platform_program_killed(&program->program);
        }
        platform_program_closed(&program->program);
        memor.set(&(MemoriaCfg){.dst = program, .val = 0, .bytes = EMBED_SIZEOF(*program)});
    }
}

// What one call of far_output_sent works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned char piece[PROGRAMS_PIECE];
} CliFarOutputSentCell;

// far_output_sent, working in `cell`
static int far_output_sent_with(CliRemoteFarProgram *program, CliRemoteLink *link, unsigned int stream,
                                CliFarOutputSentCell *cell)
{
    int *const done = (stream == 1u) ? &program->out_done : &program->err_done;
    const unsigned long long handle = (stream == 1u) ? program->program.out : program->program.err;
    // The start asks for a pipe of output (PLATFORM_OUTPUT_APART), and a terminal gives its output on `out`. A program
    // with no pipe of errors starts with its errors done. A stream with no handle thus comes here done. The test of the
    // handle never decides, and the coverage report drops it
    if (*done || (handle == 0ULL)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        *done = 1;
        return 0;
    }
    const unsigned long long room = EMBED_CALL(cli_remote.room, CliRemoteCfg, .link = link);
    const unsigned long long reach = (program->credit < room) ? program->credit : room;
    if (reach <= (PROGRAMS_HEAD + 1ULL))
    {
        return 0;
    }
    const unsigned long long capacity = reach - PROGRAMS_HEAD - 1ULL;
    int ended = 0;
    const unsigned long long got = platform_program_read_ready(
        handle, cell->piece, (capacity < PROGRAMS_PIECE) ? capacity : PROGRAMS_PIECE, &ended);
    *done = ended && (got == 0ULL);
    if ((got > 0ULL) && message_bytes_sent(link, PROGRAMS_OUTPUT, program->key, stream, cell->piece, got))
    {
        program->credit -= got;
        return 1;
    }
    return 0;
}

// The output of `stream` of a far program read and sent, as far as its credit and the link's room reach: 1 where it
// sent any. A stream that reaches its end sends no more
static int far_output_sent(CliRemoteFarProgram *program, CliRemoteLink *link, unsigned int stream)
{
    CliFarOutputSentCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_remote_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = far_output_sent_with(program, link, stream, cell);
    g_platform_guard->buf_release(cell, g_remote_owner);
    return done;
}

int cli_remote_far_step(CliRemoteFarPrograms *far, CliRemoteLink *link)
{
    int worked = 0;
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        CliRemoteFarProgram *const program = &far->programs[at];
        if (!program->used || program->ended)
        {
            continue;
        }
        worked = far_output_sent(program, link, 1u) || worked;
        worked = far_output_sent(program, link, 2u) || worked;
        if (program->input_size > 0ULL)
        {
            const long long put = platform_pipe_offered(program->program.in, program->input, program->input_size);
            // a count of at most the input kept, or all of it where the program closed its input
            const unsigned long long taken = (put < 0LL) ? program->input_size : (unsigned long long)put;
            memor.move_down(&(MemoriaCfg){
                .dst = program->input, .src = &program->input[taken], .bytes = program->input_size - taken});
            program->input_size -= taken;
            unsigned char credit[4];
            remote_number_put(credit, taken, 4u);
            worked =
                ((taken > 0ULL) && message_sent(link, PROGRAMS_INPUT_CREDIT, program->key, credit, 4ULL)) || worked;
        }
        if (program->input_closed && (program->input_size == 0ULL) && !program->input_shut)
        {
            platform_program_input_closed(&program->program);
            program->input_shut = 1;
        }
        long long code = 0LL;
        if (program->out_done && program->err_done && platform_program_polled(&program->program, &code))
        {
            unsigned char ended[9];
            ended[0] = (code < 0LL) ? 1u : 0u;
            // the code of an end, sent as eight bytes
            remote_number_put(&ended[1], (unsigned long long)code, 8u);
            program->ended = message_sent(link, PROGRAMS_ENDED, program->key, ended, EMBED_SIZEOF(ended));
            worked = worked || program->ended;
        }
    }
    return worked;
}

void cli_remote_far_ended(CliRemoteFarPrograms *far)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        CliRemoteFarProgram *const program = &far->programs[at];
        if (program->used)
        {
            if (!program->ended)
            {
                platform_program_killed(&program->program);
            }
            platform_program_closed(&program->program);
        }
    }
    memor.set(&(MemoriaCfg){.dst = far, .val = 0, .bytes = EMBED_SIZEOF(*far)});
}
