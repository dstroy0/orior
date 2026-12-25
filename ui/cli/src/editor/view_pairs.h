// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_pairs.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_PAIRS_H
#define EDITOR_VIEW_PAIRS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

// The closer of the pair `unit` opens, and a quote's closer is itself, or 0 where it opens none. Then whether `unit`
// closes a pair or is a quote. Last, whether it closes a bracket pair, one whose closer is not its opener
unsigned int view_closer_get(const ViewCtx *args);

int view_closes(const ViewCtx *args);

int view_closes_bracket(const ViewCtx *args);

// whether `open` and `close` are a bracket pair of the language's, or a quote and itself where `quoted` is 1
int view_on_pair(const ViewCtx *args);

// The bracket pair at the cursor of `read`, into its `pair` and `found`. The read takes the cursor's line alone first,
// and a cursor on no bracket ends there, which is most cursor moves. A bracket at the cursor widens the reach a step at
// a time, to CLI_VIEW_PAIR_LINES above and below. It stops once its peer is in the lines read. `found` is 0 where no
// bracket of a pair is at the cursor, its peer lies past the reach, or the lines do not read
void view_pair_read(const ViewCtx *args);

// the request of `view` at its cursor, with the text's serial and its state count, into `read`
void view_pair_request(const ViewCtx *args);

// whether `one` and `other` ask for the same pair: the same text, serial, state count and cursor
int view_pair_same(const ViewCtx *args);

int view_pair(const ViewCtx *args);

#endif
