// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_rows.c: the buttons of Spine that choose the records of the Graph. Unlocked, the Graph shows the
// record of the cursor of the text, or each bone where the cursor is on no record. Lock keeps the records on show
// while the cursor moves. Refresh shows the records of the cursor again, and the lock stays. Select puts the cursor on
// the statement of the first record on show
#include "skeleton_editor_internal.h"

void cli_skeleton_rows_locked(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->graph_locked = !editor->graph_locked;
    skeleton_editor_graph_read();
}

void cli_skeleton_rows_refreshed(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int locked = editor->graph_locked;
    editor->graph_locked = 0;
    skeleton_editor_graph_read();
    editor->graph_locked = locked;
}

unsigned long long cli_skeleton_rows_selected(const CliSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned long long line = 0ULL;
    for (unsigned int at = editor->graph_rows; at > 0u; at -= 1u)
    {
        const CliSkeletonGraphRow *const row = &editor->graph[at - 1u];
        line = (row->kind == REDDO2D_DOPESHEET_RECORD) ? (unsigned long long)row->line : line;
    }
    return line;
}
