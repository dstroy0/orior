// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_programs.c: the programs of the remote mode. The near end hands each caller the ends of pipes of this process
// and moves the bytes between them and the link. The far host runs each program and moves its bytes between it and the
// link (remote_programs.h)
#include "../command_line/serial.h"
#include "remote_programs.h"
#include "remote_internal.h"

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

// One program of the near end. It holds its key, its end, and the ends of its pipes, the caller's and its own. Then
// come the output that its pipes kept back, by stream, the credit that went to the far host, and the input's credit
typedef struct
{
    int used;
    unsigned int key;
    int ended;
    long long code;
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

// The near end: its link, the next key, and its programs. The owner of the remote mode alone reads and writes them
static struct
{
    CliRemoteLink *link;
    unsigned int next_key;
    RemoteNearProgram programs[CLI_REMOTE_PROGRAMS_MAX];
} s_near = {NULL, 1u, {{0}}};

static CliSerial s_remote_owner = CLI_SERIAL_INIT(s_remote_owner);

CliSerial *cli_remote_owner(void)
{
    return &s_remote_owner;
}

// One call on the near end, given to the owner: the call, the program that it names, and its answer
typedef struct
{
    const CliRemoteProgramsCfg *args;
    const PlatformProgram *program;
    int result;
} RemoteNearCall;

// the link of the near end set, on the thread of the owner
static void near_linked_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const RemoteNearCall *const own = (const RemoteNearCall *)context;
    s_near.link = own->args->link;
}

void cli_remote_programs_linked(const CliRemoteProgramsCfg *args)
{
    RemoteNearCall own = {args, NULL, 0};
    cli_serial_run(&s_remote_owner, near_linked_owned, &own);
}

int cli_remote_programs_on(void)
{
    return s_near.link != NULL;
}

int cli_remote_program_is(const PlatformProgram *program)
{
    return (program->id & CLI_REMOTE_PROGRAM_MARK) != 0ULL;
}

// the program of the near end with `key`, or NULL where none has it
static RemoteNearProgram *near_found(unsigned int key)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        if (s_near.programs[at].used && (s_near.programs[at].key == key))
        {
            return &s_near.programs[at];
        }
    }
    return NULL;
}

// The message of `kind` for the program `key` sent with the `size` bytes of `fields`: 1, or 0 where the link takes it
// not now. The owner alone makes the call
static int message_sent(CliRemoteLink *link, unsigned int kind, unsigned int key, const unsigned char *fields,
                        unsigned long long size)
{
    unsigned char head[PROGRAMS_HEAD + 16u];
    if (size > 16ULL)
    {
        return 0;
    }
    // a kind of message, below 256
    head[0] = (unsigned char)kind;
    remote_number_put(&head[1], key, 4u);
    memor.cpy(&(MemoriaCfg){.dst = &head[PROGRAMS_HEAD], .src = fields, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_PROGRAMS, .bytes = head,
                      .size = PROGRAMS_HEAD + size, .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
}

// The message of `kind` for the program `key`, its head and then `size` bytes of `bytes`, built in `room` and sent: 1,
// or 0 where the link takes it not now
static int message_bytes_sent(CliRemoteLink *link, unsigned int kind, unsigned int key, unsigned int stream,
                              const unsigned char *bytes, unsigned long long size)
{
    static unsigned char s_room[PROGRAMS_HEAD + 1u + PROGRAMS_PIECE];
    if (size > PROGRAMS_PIECE)
    {
        return 0;
    }
    // a kind of message and a stream, each below 256
    s_room[0] = (unsigned char)kind;
    remote_number_put(&s_room[1], key, 4u);
    s_room[PROGRAMS_HEAD] = (unsigned char)stream;
    memor.cpy(&(MemoriaCfg){.dst = &s_room[PROGRAMS_HEAD + 1u], .src = bytes, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_PROGRAMS, .bytes = s_room,
                      .size = PROGRAMS_HEAD + 1ULL + size, .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
}

// the text `text` put in the start's message after the bytes before it, with its 0
static void start_text_put(VerbaLinea *line, const char *text)
{
    mmgr_line_put(line, (text != NULL) ? text : "");
    mmgr_line_ch(line, '\0');
}

// the program's pipes and its cell of kept output given back, and its place freed. The owner alone makes the call
static void near_freed(RemoteNearProgram *program)
{
    const unsigned long long ends[6] = {program->out_read, program->out_write, program->err_read,
                                        program->err_write, program->in_read,  program->in_write};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (ends[at] != 0ULL)
        {
            platform_pipe_closed(ends[at]);
        }
    }
    g_platform_guard->persistent_buf_release(program->held, g_cli_remote_owner);
    memor.set(&(MemoriaCfg){.dst = program, .val = 0, .bytes = sizeof(*program)});
}

// the start of a program of the far host, on the thread of the owner
static void near_started_owned(void *context)
{
    // Explicit cast reads the context as the start that the caller gave
    RemoteNearCall *const own = (RemoteNearCall *)context;
    const CliRemoteProgramsCfg *const args = own->args;
    const PlatformStart *const start = args->start;
    // the message of the start: its flags, its size, its folder, its words and its settings
    static char s_message[CLI_REMOTE_SMALL];
    RemoteNearProgram *program = NULL;
    for (unsigned int at = 0u; (program == NULL) && (at < CLI_REMOTE_PROGRAMS_MAX); at += 1u)
    {
        program = s_near.programs[at].used ? NULL : &s_near.programs[at];
    }
    if ((program == NULL) || (s_near.link == NULL))
    {
        mmgr_line_put(args->err_msg, (program == NULL) ? "the far host runs no more programs at once"
                                                       : "the remote mode has no link to its far host");
        own->result = 0;
        return;
    }
    memor.set(&(MemoriaCfg){.dst = program, .val = 0, .bytes = sizeof(*program)});
    program->used = 1;
    program->key = s_near.next_key;
    s_near.next_key = (s_near.next_key + 1u) & 0x7FFFFFFFu;
    program->has_err = !args->terminal;
    program->has_in = args->terminal || start->input_piped;
    program->input_credit = CLI_REMOTE_INPUT_HELD;
    // the kept output lives with the program, two streams of it
    program->held = g_platform_guard->persistent_buf_alloc(2ULL * CLI_REMOTE_HELD_OUTPUT, g_cli_remote_owner);
    int made = (program->held != NULL) && platform_pipe_pair(&program->out_read, &program->out_write, 1);
    made = made && (!program->has_err || platform_pipe_pair(&program->err_read, &program->err_write, 1));
    made = made && (!program->has_in || platform_pipe_pair(&program->in_read, &program->in_write, 0));
    VerbaLinea line = {s_message, sizeof(s_message), 0ULL};
    mmgr_line_ch(&line, (char)PROGRAMS_START);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        mmgr_line_ch(&line, (char)((program->key >> (8u * at)) & 0xFFu));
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
    while ((start->words[words] != NULL) && (words < PROGRAMS_WORDS_MAX))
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
        mmgr_line_ch(&line, (start->settings[at].value != NULL) ? 1 : 0);
        start_text_put(&line, start->settings[at].value);
    }
    char why[128];
    VerbaLinea refused = {why, sizeof(why), 0ULL};
    const int whole = mmgr_line_ok(&line) && (words < PROGRAMS_WORDS_MAX);
    const int sent = made && whole &&
                     (EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = s_near.link, .channel = CLI_REMOTE_PROGRAMS,
                                 .bytes = (const unsigned char *)s_message, .size = line.at,
                                 .err_msg = &refused) == CLI_REMOTE_QUEUED);
    if (!sent)
    {
        near_freed(program);
        mmgr_line_put(args->err_msg, !made    ? "the pipes of a program of the far host could not be made"
                                     : !whole ? "the start of a program of the far host passes its bound"
                                              : "the link to the far host takes no start now");
        own->result = 0;
        return;
    }
    PlatformProgram *const out = args->program;
    memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = sizeof(*out)});
    out->id = CLI_REMOTE_PROGRAM_MARK | program->key;
    out->out = program->out_read;
    out->err = program->err_read;
    out->in = program->in_write;
    // the caller owns its ends from now on, and the program keeps only its own
    program->out_read = 0ULL;
    program->err_read = 0ULL;
    program->in_write = 0ULL;
    own->result = 1;
}

int cli_remote_program_started(const CliRemoteProgramsCfg *args)
{
    RemoteNearCall own = {args, NULL, 0};
    cli_serial_run(&s_remote_owner, near_started_owned, &own);
    return own.result;
}

// the program's own write ends closed, once the far host ended it and its pipes took every kept byte. The caller then
// reads the ends of its pipes
static void near_writes_closed(RemoteNearProgram *program)
{
    if (!program->ended || program->writes_closed || (program->held_size[0] != 0ULL) ||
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
    RemoteNearProgram *const program = near_found((unsigned int)remote_number_read(&bytes[1], 4u));
    if (program == NULL)
    {
        return;
    }
    const unsigned int kind = bytes[0];
    if ((kind == PROGRAMS_OUTPUT) && (size > PROGRAMS_HEAD))
    {
        const unsigned int stream = (bytes[PROGRAMS_HEAD] == 2u) ? 1u : 0u;
        const unsigned long long count = size - PROGRAMS_HEAD - 1ULL;
        const unsigned long long room = CLI_REMOTE_HELD_OUTPUT - program->held_size[stream];
        const unsigned long long kept = (count < room) ? count : room;
        memor.cpy(&(MemoriaCfg){.dst = &program->held[(stream * CLI_REMOTE_HELD_OUTPUT) + program->held_size[stream]],
                                .src = &bytes[PROGRAMS_HEAD + 1u], .bytes = kept});
        program->held_size[stream] += kept;
        program->taken_since_credit += near_held_given(program, stream);
    }
    else if ((kind == PROGRAMS_ENDED) && (size >= (PROGRAMS_HEAD + 9ULL)))
    {
        const int signaled = bytes[PROGRAMS_HEAD] != 0u;
        // the code of an end, which the far host sent as eight bytes of a long long
        const long long code = (long long)remote_number_read(&bytes[PROGRAMS_HEAD + 1u], 8u);
        program->code = signaled ? -1LL : code;
        program->ended = 1;
        near_writes_closed(program);
    }
    else if ((kind == PROGRAMS_INPUT_CREDIT) && (size >= (PROGRAMS_HEAD + 4ULL)))
    {
        program->input_credit += remote_number_read(&bytes[PROGRAMS_HEAD], 4u);
    }
}

void cli_remote_programs_fresh(void)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        RemoteNearProgram *const program = &s_near.programs[at];
        if (program->used && !program->ended)
        {
            program->ended = 1;
            program->code = -1LL;
            program->held_size[0] = 0ULL;
            program->held_size[1] = 0ULL;
            near_writes_closed(program);
        }
    }
}

int cli_remote_programs_step(void)
{
    CliRemoteLink *const link = s_near.link;
    if (link == NULL)
    {
        return 0;
    }
    int worked = 0;
    static unsigned char s_piece[CLI_REMOTE_INPUT_HELD];
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        RemoteNearProgram *const program = &s_near.programs[at];
        if (!program->used)
        {
            continue;
        }
        const unsigned long long given = near_held_given(program, 0u) + near_held_given(program, 1u);
        program->taken_since_credit += given;
        worked = worked || (given > 0ULL);
        unsigned char credit[4];
        remote_number_put(credit, program->taken_since_credit, 4u);
        if ((program->taken_since_credit >= (CLI_REMOTE_HELD_OUTPUT / 4u)) &&
            message_sent(link, PROGRAMS_OUTPUT_CREDIT, program->key, credit, 4ULL))
        {
            program->taken_since_credit = 0ULL;
        }
        near_writes_closed(program);
        // the caller's input, as far as the far host's credit and the link's room reach
        const unsigned long long room = EMBED_CALL(cli_remote.room, CliRemoteCfg, .link = link);
        const unsigned long long reach = (program->input_credit < room) ? program->input_credit : room;
        if (program->has_in && !program->input_ended && (reach > (PROGRAMS_HEAD + 1ULL)))
        {
            const unsigned long long capacity = reach - PROGRAMS_HEAD - 1ULL;
            int ended = 0;
            const unsigned long long got = platform_program_read_ready(
                program->in_read, s_piece, (capacity < sizeof(s_piece)) ? capacity : sizeof(s_piece), &ended);
            if ((got > 0ULL) && message_bytes_sent(link, PROGRAMS_INPUT, program->key, 0u, s_piece, got))
            {
                program->input_credit -= got;
                worked = 1;
            }
            if (ended && (got == 0ULL) && message_sent(link, PROGRAMS_INPUT_END, program->key, NULL, 0ULL))
            {
                program->input_ended = 1;
                worked = 1;
            }
        }
    }
    return worked;
}

// the near program of `program`, or NULL where none is. The owner alone calls this
static RemoteNearProgram *near_of(const PlatformProgram *program)
{
    // a key of a remote program, below 2^31
    return near_found((unsigned int)(program->id & 0x7FFFFFFFULL));
}

// whether the program ended, its code into the call, on the thread of the owner
static void near_polled_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    RemoteNearCall *const own = (RemoteNearCall *)context;
    RemoteNearProgram *const program = near_of(own->args->program_read);
    if (program == NULL)
    {
        *own->args->code = -1LL;
        own->result = 1;
        return;
    }
    own->result = program->ended && program->writes_closed;
    *own->args->code = program->code;
}

int cli_remote_program_polled(const CliRemoteProgramsCfg *args)
{
    RemoteNearCall own = {args, NULL, 0};
    cli_serial_run(&s_remote_owner, near_polled_owned, &own);
    return own.result;
}

long long cli_remote_program_waited(const CliRemoteProgramsCfg *args)
{
    long long code = 0LL;
    while (!EMBED_CALL(cli_remote_program_polled, CliRemoteProgramsCfg, .program_read = args->program_read,
                       .code = &code))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 2u);
    }
    return code;
}

// the signal of the call sent to the far host, on the thread of the owner
static void near_signalled_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const RemoteNearCall *const own = (const RemoteNearCall *)context;
    RemoteNearProgram *const program = near_of(own->args->program_read);
    // a signal of the protocol, below 256
    const unsigned char signal = (unsigned char)own->args->signal;
    if ((program != NULL) && !program->ended && (s_near.link != NULL))
    {
        (void)message_sent(s_near.link, PROGRAMS_SIGNAL, program->key, &signal, 1ULL);
    }
}

void cli_remote_program_signalled(const CliRemoteProgramsCfg *args)
{
    RemoteNearCall own = {args, NULL, 0};
    cli_serial_run(&s_remote_owner, near_signalled_owned, &own);
}

// the size of the call's terminal sent to the far host, on the thread of the owner: 1 into the call where it went
static void near_sized_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    RemoteNearCall *const own = (RemoteNearCall *)context;
    RemoteNearProgram *const program = near_of(own->args->program_read);
    unsigned char sizes[4];
    remote_number_put(sizes, own->args->cols, 2u);
    remote_number_put(&sizes[2], own->args->rows, 2u);
    own->result = (program != NULL) && (s_near.link != NULL) &&
                  message_sent(s_near.link, PROGRAMS_SIZE, program->key, sizes, 4ULL);
}

int cli_remote_program_sized(const CliRemoteProgramsCfg *args)
{
    RemoteNearCall own = {args, NULL, 0};
    cli_serial_run(&s_remote_owner, near_sized_owned, &own);
    return own.result;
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

// the close of the program sent to the far host and its near record given back, on the thread of the owner
static void near_closed_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    const RemoteNearCall *const own = (const RemoteNearCall *)context;
    RemoteNearProgram *const program = near_of(own->program);
    if (program == NULL)
    {
        return;
    }
    if (s_near.link != NULL)
    {
        (void)message_sent(s_near.link, PROGRAMS_CLOSE, program->key, NULL, 0ULL);
    }
    near_freed(program);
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
    RemoteNearCall own = {args, out, 0};
    cli_serial_run(&s_remote_owner, near_closed_owned, &own);
    memor.set(&(MemoriaCfg){.dst = out, .val = 0, .bytes = sizeof(*out)});
}

// ---- the far host ----

// the far program of `key` in `far`, or NULL where none has it
static CliRemoteFarProgram *far_found(CliRemoteFarPrograms *far, unsigned int key)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_PROGRAMS_MAX; at += 1u)
    {
        if (far->programs[at].used && (far->programs[at].key == key))
        {
            return &far->programs[at];
        }
    }
    return NULL;
}

// The next text of a start read at `at` of `size` bytes: the text [BORROWS], `at` past its 0. NULL where the start
// ends before a 0
static const char *start_text_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at)
{
    if (*at >= size)
    {
        return NULL;
    }
    const void *const end = memor.chr(&(MemoriaCfg){.src = &bytes[*at], .val = 0, .bytes = size - *at});
    if (end == NULL)
    {
        return NULL;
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
    (void)message_sent(link, PROGRAMS_ENDED, key, ended, sizeof(ended));
}

// a start of the near end read and run, in a terminal where its flags ask for one
static void far_started(CliRemoteFarPrograms *far, CliRemoteLink *link, unsigned int key, const unsigned char *bytes,
                        unsigned long long size)
{
    CliRemoteFarProgram *program = NULL;
    for (unsigned int at = 0u; (program == NULL) && (at < CLI_REMOTE_PROGRAMS_MAX); at += 1u)
    {
        program = far->programs[at].used ? NULL : &far->programs[at];
    }
    if ((program == NULL) || (size < (PROGRAMS_HEAD + 6ULL)))
    {
        static const char s_full[] = "the far host runs no more programs at once\n";
        far_refused(link, key, s_full, sizeof(s_full) - 1u);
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
        words_read += (words[words_read] != NULL) ? 1u : PROGRAMS_WORDS_MAX;
    }
    words[(words_read < PROGRAMS_WORDS_MAX) ? words_read : 0u] = NULL;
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
        settings[settings_read] = (PlatformSetting){name, valued ? value : NULL};
        settings_read += (name != NULL) ? 1u : PROGRAMS_SETTINGS_MAX;
    }
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    memor.set(&(MemoriaCfg){.dst = program, .val = 0, .bytes = sizeof(*program)});
    const int whole = (words_read == word_count) && (word_count > 0u) && (settings_read == setting_count);
    const PlatformStart start = {.words = words,
                                 .folder = ((folder != NULL) && (folder[0] != '\0')) ? folder : NULL,
                                 .settings = settings,
                                 .setting_count = settings_read,
                                 .input_piped = (flags & 1u) != 0u,
                                 .err_msg = &err_msg};
    const int terminal = (flags & 2u) != 0u;
    const int started = whole && (terminal ? platform_program_terminal(&start, cols, rows, &program->program)
                                           : platform_program_started(&start, &program->program));
    if (!started)
    {
        mmgr_line_put(&err_msg, whole ? "\n" : "the start of the program breaks the protocol\n");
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
    if (program == NULL)
    {
        return;
    }
    if ((kind == PROGRAMS_INPUT) && (size > (PROGRAMS_HEAD + 1ULL)))
    {
        const unsigned long long count = size - PROGRAMS_HEAD - 1ULL;
        const unsigned long long room = CLI_REMOTE_INPUT_HELD - program->input_size;
        const unsigned long long kept = (count < room) ? count : room;
        memor.cpy(&(MemoriaCfg){.dst = &program->input[program->input_size], .src = &bytes[PROGRAMS_HEAD + 1u],
                                .bytes = kept});
        program->input_size += kept;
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
        memor.set(&(MemoriaCfg){.dst = program, .val = 0, .bytes = sizeof(*program)});
    }
}

// The output of `stream` of a far program read and sent, as far as its credit and the link's room reach: 1 where it
// sent any. A stream that reaches its end sends no more
static int far_output_sent(CliRemoteFarProgram *program, CliRemoteLink *link, unsigned int stream)
{
    int *const done = (stream == 1u) ? &program->out_done : &program->err_done;
    const unsigned long long handle = (stream == 1u) ? program->program.out : program->program.err;
    if (*done || (handle == 0ULL))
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
    static unsigned char s_piece[PROGRAMS_PIECE];
    const unsigned long long capacity = reach - PROGRAMS_HEAD - 1ULL;
    int ended = 0;
    const unsigned long long got =
        platform_program_read_ready(handle, s_piece, (capacity < PROGRAMS_PIECE) ? capacity : PROGRAMS_PIECE, &ended);
    *done = ended && (got == 0ULL);
    if ((got > 0ULL) && message_bytes_sent(link, PROGRAMS_OUTPUT, program->key, stream, s_piece, got))
    {
        program->credit -= got;
        return 1;
    }
    return 0;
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
            const long long put =
                platform_pipe_offered(program->program.in, program->input, program->input_size);
            // a count of at most the input kept, or all of it where the program closed its input
            const unsigned long long taken = (put < 0LL) ? program->input_size : (unsigned long long)put;
            memor.move_down(&(MemoriaCfg){
                .dst = program->input, .src = &program->input[taken], .bytes = program->input_size - taken});
            program->input_size -= taken;
            unsigned char credit[4];
            remote_number_put(credit, taken, 4u);
            worked = ((taken > 0ULL) && message_sent(link, PROGRAMS_INPUT_CREDIT, program->key, credit, 4ULL)) || worked;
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
            program->ended = message_sent(link, PROGRAMS_ENDED, program->key, ended, sizeof(ended));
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
    memor.set(&(MemoriaCfg){.dst = far, .val = 0, .bytes = sizeof(*far)});
}
