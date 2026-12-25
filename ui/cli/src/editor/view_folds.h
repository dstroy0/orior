// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_folds.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_FOLDS_H
#define EDITOR_VIEW_FOLDS_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/command_line/command_line_base_calls.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/regexp/regexp.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../../../../includes/text/edits.h"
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
#include "view_find.h"
#include "view_keys.h"
#include "view_lines.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

// The closed fold that hides `line`, its first line above the line and its last at or below it, into `hide_timer`.
// It is the outermost where more do. Returns 1, or 0 where none does
int view_hide_timer(const ViewCtx *args);

// the text's fold opened on the line sought taken; the innermost of those that open on it or above it and reach it
void view_fold_match(const FoldEachCfg *args);

void view_fold_innermost(const FoldEachCfg *args);

// A fold of the text kept among those seen where it opens on one of the frame's rows. The call comes here in a job of
// the documents, and reads no line there
void view_fold_visit(const FoldEachCfg *args);

#endif
