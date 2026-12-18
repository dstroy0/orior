// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_symbols.h: the far tree's symbols that the panels of the window read in the remote mode. The far imp walks
// its tree, and the near end walks none. A hover, a completion and a signature each ask the far imp. The asker waits
// for the answer, CLI_REMOTE_SYMBOLS_WAIT_MS at most, and gets nothing at once where the link is down.
//
// A message of the channel CLI_REMOTE_SYMBOLS is its kind's byte, the number of its ask in four bytes, and its fields.
// The far end answers each ask on a thread of its servers, with the same number.
//
// An ask of declarations has its max in four bytes and its query. Its answer has a byte, 1 where the far tree's first
// read runs. Then each declaration has its line in four bytes, and its name, type, path and text with a 0 each. An ask
// of names has the path, and its answer has each name with a 0. An ask of a signature has its line and column in four
// bytes each, its state with a 0 and the text. Its answer has a byte, 1 where it found one, then the store
// (remote_symbols.c)
#ifndef REMOTE_SYMBOLS_H
#define REMOTE_SYMBOLS_H
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/text/edits.h"
#include "remote.h"

// the milliseconds that an asker waits for the far imp's answer
#define CLI_REMOTE_SYMBOLS_WAIT_MS 3000ULL

// The far tree's declarations of `query`, `max` at most, each passed to `each` with `context`, as
// cli_tree_declarations_each passes them. 1 where the far tree's first read still runs, else 0
int cli_remote_symbols_declarations(const CliSymbolsQueryMaxCfg *args);
// The names the far tree holds for the file at `path`, each passed to `each` with `context`. 1, or 0 where no answer
// came
int cli_remote_symbols_names(const CliSymbolsPathEachCfg *args);
// The far tree's signature of the call at `line`, `col` of the text, into `store`, as cli_symbols_signature_read
// writes it. 1 where it found one, else 0
int cli_remote_symbols_signature(const CliSymbolsPathTextSizeOutCfg *args);
// A body of the channel that came to the near end, on the mode's thread under its gate. Then the near end's answers
// let go, as the mode ends. Last, each ask that waits woken to read the state of the link again, as the state moves
void cli_remote_symbols_taken(const unsigned char *bytes, unsigned long long size);
void cli_remote_symbols_ended(void);
void cli_remote_symbols_woken(void);
// The far end's ask of `size` bytes at `bytes` on `link` lined up for a thread of its servers
void cli_remote_symbols_far_taken(CliRemoteLink *link, const unsigned char *bytes, unsigned long long size);

#endif
