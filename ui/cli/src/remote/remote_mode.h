// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_mode.h: the near end of the remote mode. It holds the link to the far host and the way that carries it: the
// ssh, or the program of docker, wsl or sh. Its own thread steps them and the programs. A connection that ends leaves
// the link whole, and the thread joins the far host again after CLI_REMOTE_MODE_RETRY_MS. The session then goes on from
// where it left off (remote_mode.c)
#ifndef REMOTE_MODE_H
#define REMOTE_MODE_H
#include "remote_ssh.h"

typedef struct CliRemoteModeCfg CliRemoteModeCfg;

// the milliseconds between a connection that ended and the next join, and of the thread's rest while no work waits
#define CLI_REMOTE_MODE_RETRY_MS 1000ULL
#define CLI_REMOTE_MODE_REST_MS 2u

// The mode begun on `host` as `user`, its far end the command `command`, the serve of the far host's imp. It starts new
// keys after `rekey_bytes` bytes, or the default where that is 0.
//
// `way` is CLI_LINK_SSH for that, the zero of the record (comms/link.h). For CLI_LINK_DOCKER or CLI_LINK_WSL, `host`
// names the container or the distribution, and `user` stays unread. The way's program then runs `command` in its
// shell, and its input and output carry the link. 1, or 0 with why given.
//
// For CLI_LINK_LOCAL, the far imp `program` runs the serve of `folder` with no shell, and `command` stays unread. That
// process is the far end. The window in the remote mode starts no program of its own and holds no tree of this machine
int cli_remote_mode_begun(const CliRemoteModeCfg *args);
// the mode ended: its thread waited for, its programs ended, its link and its ssh closed
void cli_remote_mode_ended(void);
// the state of the mode's link as its thread read it at the end of its last turn, CLI_REMOTE_NONE where no mode runs
unsigned int cli_remote_mode_state(void);
// `size` bytes of `bytes` given to the link on `channel`, from any thread: pushed on the outbound ring for the mode's
// thread to send in its order. CLI_REMOTE_QUEUED, or CLI_REMOTE_REFUSED with why given where the mode does not run
// or the cells cannot meet the message
unsigned int cli_remote_mode_sent(unsigned int channel, const unsigned char *bytes, unsigned long long size,
                                  VerbaLinea *err_msg);

struct CliRemoteModeCfg
{
    const char *host;
    const char *user;
    const char *command;
    const char *program;
    const char *folder;
    unsigned int way;
    unsigned long long rekey_bytes;
    VerbaLinea *err_msg;
};

#endif
