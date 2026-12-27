// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_programs.h: the programs that the far host runs for the near end of the remote mode. The near end starts no
// program. A start here goes over the link instead, and the caller gets the ends of pipes of this process.
// The far host's output comes into them, and the caller's input goes out of them. A wait, a kill, an interrupt and a
// new size go over the link too. The caller reads and writes the ends as the ends of a program on this machine.
//
// A message of the channel CLI_REMOTE_PROGRAMS is its kind's byte, the key of its program in four bytes, and its
// fields. The far host starts each program in its tree, with its words, its folder and its settings. It sends back its
// output, its errors and its end. A program that it cannot start ends with 127 and its reason on its errors.
//
// Each way has a credit. The far host sends a program's output only as far as the near end's credit reaches. The near
// end gives more as its pipes take the output, and so its buffer of CLI_REMOTE_HELD_OUTPUT never fills past its room.
// The near end sends input only as far as the far host's credit of CLI_REMOTE_INPUT_HELD reaches (remote_programs.c)
#ifndef REMOTE_PROGRAMS_H
#define REMOTE_PROGRAMS_H
#include "remote.h"

typedef struct CliRemoteProgramsCfg CliRemoteProgramsCfg;

// The most programs at once, and the bytes of the output that a program's pipe holds back while it is full. The bit of
// a program's id marks a program that the far host runs
#define CLI_REMOTE_PROGRAMS_MAX 64u
#define CLI_REMOTE_HELD_OUTPUT (256u << 10u)
#define CLI_REMOTE_PROGRAM_MARK (1ULL << 62u)
// the bytes of input that the far host holds for a program before it writes them, the credit of the near end
#define CLI_REMOTE_INPUT_HELD 4096u

// the signals that the near end sends: a kill, a kill of the group, an interrupt, a stop of the tree, and a hang-up
#define CLI_REMOTE_KILL 1u
#define CLI_REMOTE_GROUP_KILL 2u
#define CLI_REMOTE_INTERRUPT 3u
#define CLI_REMOTE_TREE_STOP 4u
#define CLI_REMOTE_HANG_UP 5u

// The link of the near end given to the programs, or EMBED_NULL where the mode ends. Every call here and every step of
// the link runs on the mode's thread
void cli_remote_programs_linked(const CliRemoteProgramsCfg *args);
// 1 where the near end has a link for its starts
int cli_remote_programs_on(void);
// 1 where `program` is one that the far host runs
int cli_remote_program_is(const PlatformProgram *program);
// The program of `start` started on the far host: in a terminal `cols` wide and `rows` tall where `terminal` is 1. Its
// ends go into `program`. 1, or 0 with why given
int cli_remote_program_started(const CliRemoteProgramsCfg *args);
// the end of the program waited for, its code the answer, -1 where a signal ended it
long long cli_remote_program_waited(const CliRemoteProgramsCfg *args);
// 1 with its code into `code` where the program ended, else 0
int cli_remote_program_polled(const CliRemoteProgramsCfg *args);
// the signal `signal` sent to the program
void cli_remote_program_signalled(const CliRemoteProgramsCfg *args);
// the terminal of the program given the size `cols` by `rows`: 1, or 0 where the link has no room now
int cli_remote_program_sized(const CliRemoteProgramsCfg *args);
// the program's input closed, which it reads as its end
void cli_remote_program_input_closed(const CliRemoteProgramsCfg *args);
// the program let go: its ends closed, and the far host told to end it where it runs
void cli_remote_program_closed(const CliRemoteProgramsCfg *args);
// one step of the near end's programs, on the mode's thread: input sent and output given to the pipes. 1 where it did
// work
int cli_remote_programs_step(void);
// a message of the channel that came to the near end, on the mode's thread, in the link's step
void cli_remote_programs_taken(const unsigned char *bytes, unsigned long long size);
// Every program of the near end ended with -1, as the far host began a new session without them. It runs on the
// mode's thread, or at the end of the mode
void cli_remote_programs_fresh(void);
// The message `bytes` of `size` bytes on the channel of the programs, which the mode's thread sent into the link or
// that the link refused. The program of a start may then take its input, and a closed program's record goes back
void cli_remote_programs_went(const unsigned char *bytes, unsigned long long size);

// The far host's programs of one session: each program's key, its program and whether its end went. Where the session
// ends, each program ends (remote_programs.c)
typedef struct
{
    int used;
    unsigned int key;
    PlatformProgram program;
    int terminal;
    int ended;
    int out_done;
    int err_done;
    int input_shut;
    unsigned long long credit;
    unsigned char input[CLI_REMOTE_INPUT_HELD];
    unsigned long long input_size;
    int input_closed;
} CliRemoteFarProgram;

typedef struct
{
    CliRemoteFarProgram programs[CLI_REMOTE_PROGRAMS_MAX];
} CliRemoteFarPrograms;

// a message of the channel that came to the far host, for the programs of the session `far` on `link`
void cli_remote_far_taken(CliRemoteFarPrograms *far, CliRemoteLink *link, const unsigned char *bytes,
                          unsigned long long size);
// one step of the far host's programs of a session: output read and sent, input written, ends sent. 1 where it did work
int cli_remote_far_step(CliRemoteFarPrograms *far, CliRemoteLink *link);
// every program of a session ended
void cli_remote_far_ended(CliRemoteFarPrograms *far);

struct CliRemoteProgramsCfg
{
    CliRemoteLink *link;
    const PlatformStart *start;
    int terminal;
    unsigned int cols;
    unsigned int rows;
    PlatformProgram *program;
    const PlatformProgram *program_read;
    long long *code;
    unsigned int signal;
    VerbaLinea *err_msg;
};

#endif
