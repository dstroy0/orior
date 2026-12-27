// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_tree.h: the far host's tree in the remote mode. The far host's imp lists its whole tree, each file that git
// tracks or would track. It sends the paths in one body, in the order of their bytes. The near end keeps them, and its
// explorer lists a folder from them. The near end asks for the tree as the mode begins, and again where the far host
// begins a new session.
//
// A message of the channel CLI_REMOTE_TREE is its kind's byte and its fields. An ask has no field. A tree has the count
// of its paths in four bytes, then each path from the tree's top with a 0 at its end (remote_tree.c)
#ifndef REMOTE_TREE_H
#define REMOTE_TREE_H
#include "remote.h"

// One child of a folder of the far tree, passed to a caller with its `context`. It has its name and its path from the
// tree's top, and 1 where it is a folder
typedef void (*CliRemoteTreeEach)(void *context, const char *name, const char *path, int folder);

// The near end's ask sent on `link`. 1 where the link queued it, else 0
int cli_remote_tree_asked(CliRemoteLink *link);
// A body of the channel that came to the near end, on the mode's thread. A tree takes the place of the last one,
// and the explorer lists again
void cli_remote_tree_taken(const unsigned char *bytes, unsigned long long size);
// The children of the folder `dir` of the far tree, "" for its top, each passed to `each` with `context`. A folder
// comes once. 1, or 0 where no tree came yet or the cells refuse the read
int cli_remote_tree_children(const char *dir, CliRemoteTreeEach each, void *context);
// the near end's tree let go, as the mode ends
void cli_remote_tree_ended(void);
// The far end's answer on `link` to an ask of `size` bytes at `bytes`: the tree at `root`, none where `root` is
// EMBED_NULL
void cli_remote_tree_far_taken(CliRemoteLink *link, const char *root, const unsigned char *bytes,
                               unsigned long long size);

#endif
