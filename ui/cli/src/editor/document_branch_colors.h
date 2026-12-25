// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_colors.h: the calls of document_branch.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in document_branch.c.
#ifndef EDITOR_DOCUMENT_BRANCH_COLORS_H
#define EDITOR_DOCUMENT_BRANCH_COLORS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_lines.h"
#include "document_branch_scopes.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

// the lines from `first` to before `end` of `one` walked where they save no runs that are, their columns cut at
// `columns`
void document_branch_lines_walk(const DocumentBranchCtx *args);

// the `capacity` lines that `number` names, walked, with those that follow one another together. The call cuts each at
// `columns` where that is not 0, and widens the lines that the frame mirrors to them where `mirrored`. The return is
// the words that their runs take, counted from the records
unsigned long long document_branch_runs_walked(const DocumentBranchCtx *args);

// Each word put once. The call orders the words by their hash, with a stable sort, so that the first of a hash comes
// first. A word that an earlier word of its hash repeats takes the length 0. Then the words close up over those, in
// the order that they came. `order` and `room` hold the count of places of the words
void document_branch_words_once(CliDocumentWords *words, BranchWordPlace *order, BranchWordPlace *room);

// the words of the lines of the text from `from` to before `to`, counted into `max_pointer`, with their units into
// `units_pointer`. The call leaves out the word typed at the cursor. A paged text gives none
void document_branch_words_count(const DocumentBranchCtx *args);

// the words of the lines of the text from `from` to before `to`, put in `words`. Each goes as the bytes of its units,
// three for each unit at the max. A word goes in as often as the lines give it. The call leaves out the word typed at
// the cursor
void document_branch_words_fill(const DocumentBranchCtx *args);

void document_branch_name_pass(const NameEachCfg *args);

CliBranchRange document_branch_range_begin(const DocumentBranchCtx *args);

void document_branch_range_color(const DocumentBranchCtx *args);

// the first line from `low` to before `high`, past `low` where it is not the first of the text, that no work claims.
// The walk entered it in another state than the one that the line above it ends in. The return is CLI_DOC_NONE where
// none is
unsigned int document_branch_entered_astray(const DocumentBranchCtx *args);

// the telemetry line of the walk: `walk <key> colored <first> <end> origin <origin>`. It is the lines of the text under
// the key that the step colored, from `low` to before `high`. Then the line that the walk spread out from
void document_branch_telemetry(const DocumentBranchCtx *args);

#endif
