// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_scopes.h: the calls of document_branch.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in document_branch.c.
#ifndef EDITOR_DOCUMENT_BRANCH_SCOPES_H
#define EDITOR_DOCUMENT_BRANCH_SCOPES_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_lines.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

#define CLI_DOC_FOUND_HEAD 5u

// the folds of `one` found, each passed to `each` with its first line and the last line that it hides. Then whether it
// shows the line that it closes on after what it hides. Each fold is the widest of the regions that open on its first
// line, in the order of their first lines. For a paged text, they are those of the lines that the view mirrors alone.
// There are none where the cells cannot meet the capacity that the call finds them in. This runs as a job of the
// store
void document_branch_folds_each(const DocumentBranchCtx *args);

// whether the folds of `one` go on. That is where its regions moved since they last went, and the walk colored every
// line of it. The step of the walk over it colored none, no coloring under way claims any, and the view mirrors lines
// of it
int document_branch_folds_ready(const DocumentBranchCtx *args);

// the scope written at the place `place` among the states of `one`, read into `scope`. The call reads as far as the
// text of each name is within it, and saves its place. It is empty where `place` is CLI_DOC_NONE or past the states
void document_branch_scope_read(const DocumentBranchCtx *args);

// the leaves of one line, colored inside the step's job. The call names its runs through the scope, and reads its
// regions.
// It writes the state that the colorer leaves it in, and the scope that it ends in, as a record of its own. That goes
// after what the bundle found on the lines before it. It writes nothing where the cells refused the capacity for one
// before it, or refuse it
void document_branch_find(const CliLeavesEachCfg *args);

// what `finding` found on the lines from `first`, put into `one` in turn. The walk enters the first line in the state
// `*entering`, and in the scope at the place `place` among the states of the text. For each line, the call puts:
//
// - the state that the walk entered it in, and the state that it ends in
// - its regions, and its runs saved: those of a paged text where the view mirrors the line or the range passes it on
// - the runs passed on, where the range passes it on, each no further than the columns of the text where the range
//   names them
//
// Where `stopping` is 1, the call stops at the first line that the walk entered in the state that it entered it in
// before, and sets `*stopped`. The return is the line after the last put. This runs as a job of the store
unsigned int document_branch_found_append(const DocumentBranchCtx *args);

#endif
