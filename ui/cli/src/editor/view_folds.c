// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_folds.c: the calls of view_folds.h, with the steps that only they take
#include "view_folds.h"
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
int view_hide_timer(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->folds; at += 1u)
    {
        CliViewFold fold = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view_read->fold,
                                                                     .offset = (unsigned long long)at * sizeof(fold),
                                                                     .dst = &fold,
                                                                     .bytes = sizeof(fold)});
        if ((fold.first < args->line) && (args->line <= fold.last))
        {
            *args->hide_timer = fold;
            return 1;
        }
    }
    return 0;
}

// the text's fold opened on the line sought taken; the innermost of those that open on it or above it and reach it
void view_fold_match(const FoldEachCfg *args)
{
    unsigned long long first = args->first;
    unsigned long long last = args->last;
    CliViewFoldNeedle *const needle = args->context;
    if (first == needle->line)
    {
        needle->first = first;
        needle->last = last;
        needle->found = 1;
    }
}

void view_fold_innermost(const FoldEachCfg *args)
{
    unsigned long long first = args->first;
    unsigned long long last = args->last;
    CliViewFoldNeedle *const needle = args->context;
    if ((first <= needle->line) && (needle->line <= last) && (!needle->found || (first > needle->first)))
    {
        needle->first = first;
        needle->last = last;
        needle->found = 1;
    }
}

// A fold of the text kept among those seen where it opens on one of the frame's rows. The call comes here in a job of
// the documents, and reads no line there
void view_fold_visit(const FoldEachCfg *args)
{
    CliViewFoldsSeen *const folds = args->context;
    const unsigned long long low =
        EMBED_CALL(view_rows_find, ViewCtx, .displayed = folds->displayed, .line = args->first);
    if ((low < folds->displayed->count) && (folds->displayed->number[low] == args->first) &&
        (folds->count < folds->displayed->count))
    {
        folds->seen[folds->count] = (CliViewFoldSeen){args->first, args->last, args->displayed};
        folds->count += 1ULL;
    }
}
