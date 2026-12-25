// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_edits.h: edits that the CLI answers, a change's revert among them, written into a view as one step. One undo
// takes the step back whole, and one redo brings it again (view.c)
#ifndef VIEW_EDITS_H
#define VIEW_EDITS_H
#include "../../../../includes/develop/editor/view.h"

typedef struct CliViewEditsCfg CliViewEditsCfg;

// the `count` edits at `edit`, in the order of their places in the text, with no two over the same text. Each has its
// place against the text as it was before any. The call writes them into the view under `key`, from the last to the
// first, as one step. It puts the cursor at the first edit's start. 1, or 0 with why written into `err_msg`. The edits
// written before the refused one stay in the step
int cli_view_edits_apply(const CliViewEditsCfg *args);
struct CliViewEditsCfg
{
    const char *key;
    const Edit *edit;
    unsigned int count;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*apply)(const CliViewEditsCfg *args);
} CliViewEditsNs;
EMBED_TABLE_LAYOUT(CliViewEditsNs, apply);
EMBED_TABLE_STORAGE CliViewEditsNs cli_view_edits EMBED_UNUSED = {
    .apply = cli_view_edits_apply,
};

#endif
