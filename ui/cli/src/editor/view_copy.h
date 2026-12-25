// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_copy.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_COPY_H
#define EDITOR_VIEW_COPY_H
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
#include "view_find.h"
#include "view_folds.h"
#include "view_keys.h"
#include "view_lines.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

// Whether the cursor at `at` of the `cursors` in order copies a span. With `lines`, it copies its line where the cursor
// before it is on another line. Else it copies its selection where that is not empty
int view_copied_takes(const CliViewCursor *cursors, unsigned int at, int lines);

// This function puts the selection on the system's clipboard. Where no selection is, it puts the cursor's line and
// its line end. The clipboard reads each line's span from the text's cell, and puts its own line end between lines. It
// writes the span it put into `from_pointer` and `to_pointer`. It gives 1, or 0 where the clipboard took nothing.
// The read runs as a job of the store
int view_copied(const ViewCtx *args);

#endif
