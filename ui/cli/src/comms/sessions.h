// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sessions.h: the windows on other hosts, which a window reaches as text. A session is a process that a link starts,
// the far end. That process is `imp sessions relay`, and its input and output come back on pipes. The far end runs
// each door command that it reads as the command line runs one. The answer comes back on its output. One window holds
// every session and sends one command to all of them at once.
//
// The window reads each host's answer apart and reports it under the host's name. Only text goes over the link: no
// display, no pixels, no keys. A session on this machine starts no process. The window answers each of its requests
// itself, on a bounded job, as `imp sessions relay` answers one.
//
// A frame on either pipe is a 4-byte little-endian length and that many bytes. A request holds its id, menu, command
// and words, and a 0 ends each, as the door's own do. An answer holds the id and a 0, then REACH_DONE or
// REACH_REFUSED, then its text. A session has one request in flight at a time.
//
// With the git option a session carries the tree too. A file server here, git daemon on a port of the loopback, serves
// this window's tree over git's own protocol. Over ssh, the link leads that port to the far host. The far end clones
// the tree into the address's folder where none is there. Where one is, it names this server as the remote `session`.
// There, `imp sessions pull [ref]` fetches a state of this tree and checks it out.
//
// Every host holds the named commit, nothing goes twice, and no diff comes into it (sessions.c)
#ifndef SESSIONS_H
#define SESSIONS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliSessionsCfg CliSessionsCfg;

// the bytes a frame's body takes at most, and the milliseconds the sender waits for every host's answer
#define CLI_SESSIONS_FRAME (1u << 16u)
#define CLI_SESSIONS_WAIT_MS 30000ULL

// A session joined to `address`: `user@host[:folder]`, `docker:container:folder`, `wsl:distribution:folder` or
// `local:folder`. The folder is the tree of the far window, and none names the one window there. The `count`
// `request` words come after it. A `--git` among them serves the tree at `root` to the host, and the folder takes its
// clone. 1, or 0 with why given.
//
// The second call takes the program and the `words` that run the far end, and an EMBED_NULL ends them. Its `address` is
// the name that the reports give the host. A session on this machine has no far end and no words. Its `local` is its
// place among the sessions on this machine plus one, which the caller took
int cli_sessions_join(const CliSessionsCfg *args);
int cli_sessions_join_words(const CliSessionsCfg *args);
// The tree at `root` served from this machine. The call starts the file server where it is not up. The address by
// which the far host reaches it over the `address` way, CLI_LINK_SSH and the rest, goes into `out`. 1, or 0 with why
// given
int cli_sessions_served(const CliSessionsCfg *args);
// On the far host: the call fetches the state `request[0]` of the served tree from the remote `session` of the tree
// at `root`, and checks it out. The state is HEAD where `count` is 0. The commit's hash goes into `out`. 1, or 0 with
// what git reported
int cli_sessions_pull(const CliSessionsCfg *args);
// the session on `address` ended and forgotten: 1, or 0 with why given where there is none
int cli_sessions_leave(const CliSessionsCfg *args);
// every session's address on a line of `out`, ` ended` after one whose far end ended; `no sessions` where there is none
void cli_sessions_list(const CliSessionsCfg *args);
// `command` of `menu` with `count` `request` words sent to every session: 1, or 0 with why given where there is no
// session or a session took no request. The answer gathers as the window steps
int cli_sessions_send(const CliSessionsCfg *args);
// The first call gives 1 where the window still gathers the answer of a command, or a list, join or leave waits for
// its answer. The second gives the answer into `out` once it is whole or CLI_SESSIONS_WAIT_MS passed. It sets `done`
// to 1 where every host answered that it ran. It gives 1, or 0 where nothing waits or the answer is not whole yet.
// Each host's line is its address, `: ` and its text. A refusal of the far window gives ` refused: ` and its text, and
// no answer gives ` gave no answer`
int cli_sessions_pending(void);
int cli_sessions_step(const CliSessionsCfg *args);
// A refusal that waits for its answer, with the text of `err_msg`: a join, leave or send that the window refused
// before it began
void cli_sessions_refused(const CliSessionsCfg *args);
// every session ended and forgotten
void cli_sessions_close(void);
// The far end. It reads requests from this process's input until it ends, and runs each as impero runs a command
// line. It runs them on the tree `root` where the caller names one, and writes each answer to the output. Where
// `address` names a served tree, the call first clones the tree into `root`, or names the server as its remote
// `session`. 1 as the input ends, or 0 with what git reported where the tree did not come ready
int cli_sessions_relay(const CliSessionsCfg *args);

struct CliSessionsCfg
{
    const char *address;
    const char *root;
    const char *menu;
    const char *command;
    const char *const *request;
    const char *const *words;
    unsigned int count;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    int *done;
    unsigned int local;
};

typedef struct
{
    int (*join)(const CliSessionsCfg *args);
    int (*join_words)(const CliSessionsCfg *args);
    int (*leave)(const CliSessionsCfg *args);
    void (*list)(const CliSessionsCfg *args);
    int (*send)(const CliSessionsCfg *args);
    int (*step)(const CliSessionsCfg *args);
    void (*refused)(const CliSessionsCfg *args);
    int (*served)(const CliSessionsCfg *args);
    int (*pull)(const CliSessionsCfg *args);
    int (*relay)(const CliSessionsCfg *args);
} CliSessionsNs;
EMBED_TABLE_LAYOUT(CliSessionsNs, join, join_words, leave, list, send, step, refused, served, pull, relay);
EMBED_TABLE_STORAGE CliSessionsNs cli_sessions EMBED_UNUSED = {
    .join = cli_sessions_join,
    .join_words = cli_sessions_join_words,
    .leave = cli_sessions_leave,
    .list = cli_sessions_list,
    .send = cli_sessions_send,
    .step = cli_sessions_step,
    .refused = cli_sessions_refused,
    .served = cli_sessions_served,
    .pull = cli_sessions_pull,
    .relay = cli_sessions_relay,
};
#endif
