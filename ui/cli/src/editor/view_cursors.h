// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_cursors.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_CURSORS_H
#define EDITOR_VIEW_CURSORS_H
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
#include "view_keys.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

// The place `at` kept on the same record as the record at `from` moves to `to`, the records between one place. -1
// stays -1
int view_place_moved(const ViewPlaceMoveCtx *args);

int view_before(const ViewCtx *args);

void view_selection(const ViewCtx *args);

int view_select(const ViewCtx *args);

// whether the selection of the cursor `one` is empty
int view_cursor_empty(const CliViewCursor *one);

// the start of the selection of the cursor `one`, its anchor or its cursor, the one that comes first
Position view_cursor_start(const CliViewCursor *one);

// the end of the selection of the cursor `one`, its anchor or its cursor, the one that comes last
Position view_cursor_end(const CliViewCursor *one);

// The cursors of the view `view` copied into a temporary cell with room for `count` records at the least. Its own
// cursor comes first, then those beside it in the order they came. Returns the cell, or EMBED_NULL where no cell is
// there. The caller gives it back
CliViewCursor *view_cursors_list(const ViewCtx *args);

// The numbers of the `count_u32` cursors of `cursors` into `order`, in the order of the starts of their selections.
// `work` is a table of as many. It is a merge sort, and level ones keep their order
void view_cursors_sorted(const ViewCtx *args);

// The cursors of the view `view` copied into a temporary cell in the order that view_cursors_each runs them, the order
// of the starts of their selections. There are as many as its others and its own. Returns the cell, or EMBED_NULL where
// no cell is there. The caller gives it back
CliViewCursor *view_cursors_ordered(const ViewCtx *args);

// The cursors of `cursors` in the order `order` gives, those that overlap made one, as VS Code makes them one. Two
// overlap where the later starts before the earlier ends, or at its end where either is empty. The one first in
// `cursors` stays, and its selection covers both, its cursor at the same end of it. The one that goes has its number
// cleared in `kept`
void view_cursors_joined(const ViewCtx *args);

unsigned int view_cursors_frame(const ViewCtx *args);

Position view_position_map(const ViewCtx *args);

// the spans that hold the selection read off the text the document gives
void view_grow_spans(const EachTextLengthCfg *args);

// whether the selection is Expand Selection's last, with a step to take back
int view_still_grow(const ViewCtx *args);

#endif
