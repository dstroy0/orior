// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_act.h: a commit, a pull, a push or a roll back of the changes, one at a time on a worker of the job ring. The
// jobs of the changes alone call these functions (git_act.c)
#ifndef CLI_GIT_ACT_H
#define CLI_GIT_ACT_H
#include "git.h"

// What git is to do in the tree at `root`:
//
// - `which`: one of CLI_CHANGES_COMMIT, CLI_CHANGES_COMMIT_PUSH, CLI_CHANGES_PULL, CLI_CHANGES_PUSH and
//   CLI_CHANGES_ROLLBACK
// - `message`: the message of a commit
// - `paths`: `whole` files that a commit takes whole, or that a roll back rolls
// - `parts`: `part_count` files that a commit takes in part
// - `woken`: what the worker calls at the end, EMBED_NULL for nothing
typedef struct
{
    const char *root;
    unsigned int which;
    const char *message;
    const char *const *paths;
    unsigned int whole;
    const CliGitPart *parts;
    unsigned int part_count;
    void (*woken)(void);
} CliGitActCfg;

// The act given to a worker with a copy of its words, or run here where no worker runs. 1, or 0 where an act goes on
// already or the pool has no cell for the words
int cli_git_act_begin(const CliGitActCfg *args);
// 1 while an act goes on, or its end waits for cli_git_act_ended
int cli_git_act_going(void);
// 1 once as the act ended. The calls below then read it, until the next begin
int cli_git_act_ended(void);
// which act it was, and whether git did it
unsigned int cli_git_act_which(void);
int cli_git_act_done(void);
// the refusal of git with its bytes in `length`, a line for each file that a roll back could not roll
const char *cli_git_act_why(unsigned long long *length);
// whether `message` is the message of the act
int cli_git_act_message_is(const char *message);
// the file `at` of the whole files into `path_out`, sized PATH_MAX_LEN. 1, or 0 where there is none
int cli_git_act_file(unsigned int at, char *path_out);

#endif
