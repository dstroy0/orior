// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_views.h: the files of the far tree that the window edits in the remote mode. The far end sends the text of a
// file to the near end as the file opens. The window edits its own copy, and each input of the file's view goes to the
// far end. The far end applies each input to a view of its own on the same file, and it saves the file there. Its
// language servers read that view, and their reports of diagnostics come to the window's problems.
//
// A message of the channel CLI_REMOTE_VIEWS is its kind's byte, the path of its file from the tree's top with a 0, and
// its fields. An open and a save have no field. A text has the file's bytes. An input has its numbers in eight bytes
// each, then its key's name with a 0, then its text. A refusal has its reason. A report has the bytes of the servers'
// report cell, none where the file has no diagnostics (remote_views.c)
#ifndef REMOTE_VIEWS_H
#define REMOTE_VIEWS_H
#include "../../../../includes/develop/editor/view.h"
#include "remote.h"

// The most files whose texts the near end waits on at once. Then what a read of a far file gives. Its text came and
// went to the caller, it waits on the far end, or the far end refused it with why given
#define CLI_REMOTE_VIEWS_MAX 16u
// The rows and columns of a far view as it opens. The near end's first size takes their place
#define CLI_REMOTE_VIEW_ROWS 48u
#define CLI_REMOTE_VIEW_COLUMNS 160u
#define CLI_REMOTE_VIEW_CAME 1
#define CLI_REMOTE_VIEW_WAITS 0
#define CLI_REMOTE_VIEW_REFUSED (-1)

// The text of a far file, `size` bytes of `bytes`, passed to a caller with its `context`
typedef void (*CliRemoteViewEach)(void *context, const char *bytes, unsigned long long size);

// The text of the file `path` of the far tree. The first call asks the far end to open it. A call after the text came
// passes the text to `each` with `context`, and lets it go. The answer is one of the three above
int cli_remote_view_text(const char *path, CliRemoteViewEach each, void *context, VerbaLinea *err_msg);
// the input `input` of the view under `key` sent to the far end, where the key is a file's
void cli_remote_view_input(const char *key, const ViewInput *input);
// The save of the view under `key` sent to the far end. 1 where the link took it, else 0 with why given
int cli_remote_view_save(const char *key, VerbaLinea *err_msg);
// 1 once for each run of texts and answers that came since the last ask, read on the window's thread. Then the reason
// of the last refusal of a save into `why`, sized for ERR_MSG_MAX_LEN, where one came: 1, else 0
int cli_remote_views_changed(void);
int cli_remote_views_refused(char *why);
// A body of the channel that came to the near end, on the mode's thread under its gate
void cli_remote_views_taken(const unsigned char *bytes, unsigned long long size);
// the near end's texts let go, as the mode ends
void cli_remote_views_ended(void);
// The far end's answer on `link` to a body of `size` bytes at `bytes`, for the tree at `root`. A far view opens in the
// server of its language, and each input that changes its text goes to the server. The server's reports wait for the
// far end's step, which sends each on its link. Then the reports of `link` dropped, as its session ends
void cli_remote_views_far_taken(CliRemoteLink *link, const char *root, const unsigned char *bytes,
                                unsigned long long size);
void cli_remote_views_far_step(void);
void cli_remote_views_far_ended(const CliRemoteLink *link);
// `size` bytes of `bytes` kept for the far end's step to send on `channel` of `link`, from any thread. A message past
// the room of the queue goes
void cli_remote_far_queued(CliRemoteLink *link, unsigned int channel, const unsigned char *bytes,
                           unsigned long long size);

#endif
