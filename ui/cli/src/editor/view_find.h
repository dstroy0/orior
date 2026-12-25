// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_find.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_FIND_H
#define EDITOR_VIEW_FIND_H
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
#include "view_cursors.h"
#include "view_edits.h"
#include "view_keys.h"
#include "view_lines.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

unsigned short *view_query_copy(const ViewCtx *args);

// The places of the needle `needle` in the text of the view `view_read` into `found`, a paged text's through the
// pages, CLI_VIEW_MATCHES at max. Returns 1, or 0 where no cell is there for the search
int view_matches_find(const ViewCtx *args);

// the place among the frame's rows `displayed` of the first row at or past the line `line`, by a binary search
unsigned long long view_rows_find(const ViewCtx *args);

// find's state put in the frame: its query as UTF-8, `count` bytes at max, and its replace text, `bytes` bytes at
// max. Then its choices, and its matches on the frame's rows
void view_frame_find(const ViewCtx *args);

// The first of the view's matches whose start is not before `place`, by a binary search over the matches. They are in
// the order of their starts
unsigned long long view_match_after(const ViewCtx *args);

#endif
