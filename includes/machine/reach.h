// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reach.h: the open windows, as the command line finds them. Each window stores a file under windows/ in orior's home,
// which only the reader can read. The file names its process, the tree it has open, its comms interface, and a
// persistent key of the interface's. That key grants the channel `command` to send on, and those under `answer/` to
// listen on.
//
// A command line that runs on a tree with an open window sends the command there. The window runs it as the menu runs
// it, and answers on `answer/` and the command's id. The first command line that finds the interface shut takes away a
// file whose window no longer exists.
//
// A window's file is its process in decimal, its tree, empty for none, its address and its key, each with a 0 at its
// end. A command's bytes are its id, menu, command and words, each with a 0 at its end. An answer's bytes are
// CLI_REACH_DONE or CLI_REACH_REFUSED, and then its text (reach.c).
#ifndef REACH_H
#define REACH_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"

// the commands that wait at the interface at once, a two's power, and the bytes of the places of their ring. That is
// the interface's part of the rings block
#define CLI_REACH_RING_SHIFT 6u
#define CLI_REACH_RING_SLOTS (1u << CLI_REACH_RING_SHIFT)
#define CLI_REACH_RING_BYTES ((unsigned long long)CLI_REACH_RING_SLOTS * sizeof(EmbedTicketRingSlot))

typedef struct CliReachMenuCfg CliReachMenuCfg;
typedef struct CliReachCfg CliReachCfg;

// The fields before a command's words. Then the first byte of an answer: the command ran, or it did not. Or the window
// holds its answer until a person answers in the window. A command on hold sends the hold byte first, and its answer
// after it. Last, what `run` returns for a command whose answer the window holds, and for a command that is none of the
// window's
#define CLI_REACH_HEAD_FIELDS 3u
#define CLI_REACH_DONE '1'
#define CLI_REACH_REFUSED '0'
#define CLI_REACH_HELD '2'
#define CLI_REACH_HOLD 2
#define CLI_REACH_NONE (-1)

// What the window answered: whether the command ran, and what it reported
typedef struct
{
    int done;
    char text[CLI_ERR_MSG_MAX_LEN];
} CliReachAnswer;

// what a window stores for the command line: its process `process`, and the tree `root` that it has open, none where it
// is NULL. Also its interface's `address` and `key`. The call stores them in `home`, in a file that only the reader can
// read. 1, or 0 with why
int cli_reach_store_in(const CliReachCfg *args);
// the same of this window, in orior's home. It answers as cli_reach_store_in does
int cli_reach_store(const CliReachCfg *args);
// this window's file taken away, as the window closes
void cli_reach_forget(void);

// This window's interface, opened for every process that the container starts and for the command line. The call stores
// it for the tree `root`. 1, or 0 with the reason written.
//
// The interface's thread reads a command that comes where it got it, with its texts as places in that body. It pushes
// the command on the queue with a compare and swap, and calls `woken`. That thread then sleeps on the command's address
// until the window ran it, and the body stays as it was until then
int cli_reach_open(const CliReachCfg *args);
// on the window's thread, every command in the queue run by `run` in the order it came, with its name, words and their
// count passed on. The call answers it on the command's own channel as `run` returns. That is 1 where it ran, 0 where
// the window refused it, and CLI_REACH_NONE where the command is none of the window's. Then it wakes the interface's
// thread. 1 where any came
int cli_reach_take(const CliReachCfg *args);
// the interface closed. Every command in the queue wakes with no run, and the call lets the interface's key go
void cli_reach_close(void);
// Where `run` returns CLI_REACH_HOLD, the interface sends the hold byte, and keeps the command's thread asleep. This
// call answers the command on hold later, `done` 1 with `text` or 0 for refused, and wakes its thread. It does nothing
// where the window holds no command. The window holds one command at a time
void cli_reach_held_answer(const CliReachCfg *args);

// `command` of `menu`, with `args`, `count` of them, sent to a window open on `root` among those stored in `home`. With
// no tree named, it goes to the one open window where there is only one. Its answer goes into `answer`. 1, 0 with why,
// or -1 where no window is open there
int cli_reach_request_in(const CliReachMenuCfg *args);
// the same in orior's home. It answers as cli_reach_request_in does
int cli_reach_request(const CliReachMenuCfg *args);

struct CliReachMenuCfg
{
    const char *home;
    const char *root;
    VerbaLinea *err_msg;
    const char *menu;
    const char *command;
    const char *const *request;
    unsigned int count;
    CliReachAnswer *answer;
};

struct CliReachCfg
{
    const char *home;
    unsigned int process;
    const char *root;
    void (*woken)(void);
    int done;
    const char *text;
    int (*run)(const char *command, const char *const *words, unsigned int count);
    const char *address;
    const char *key;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*store_in)(const CliReachCfg *args);
    int (*store)(const CliReachCfg *args);
} CliReachNs;
EMBED_TABLE_LAYOUT(CliReachNs, store_in, store);
EMBED_TABLE_STORAGE CliReachNs cli_reach EMBED_UNUSED = {
    .store_in = cli_reach_store_in,
    .store = cli_reach_store,
};

typedef struct
{
    int (*request_in)(const CliReachMenuCfg *args);
    int (*request)(const CliReachMenuCfg *args);
} CliReachMenuNs;
EMBED_TABLE_LAYOUT(CliReachMenuNs, request_in, request);
EMBED_TABLE_STORAGE CliReachMenuNs cli_reach_menu EMBED_UNUSED = {
    .request_in = cli_reach_request_in,
    .request = cli_reach_request,
};

#endif
