// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_rows.c: the buttons of Spine that choose the records of the Graph and of the Dopesheet. Each acts
// on the view on show at the foot. Unlocked, the Graph shows the record of the cursor of the text, or each bone where
// the cursor is on no record. The Dopesheet shows the record of its selection (skeleton_editor_sheet_rows.c).
//
// Lock keeps the records on show while the cursor moves. Refresh shows the records of the cursor again, and the lock
// stays. Select puts the cursor on the statement of the first record on show.
//
// Ctrl+A selects each key of the curve of the last press on a key or a handle. Where the selection holds each of them,
// or no curve on show has a press, it selects each key on show
#include "skeleton_editor_internal.h"

_Static_assert(CLI_SKELETON_GRAPH_KEYS <= CLI_SKELETON_EDITOR_SHEET_KEYS,
               "the selection must hold each key of the Graph");

unsigned int skeleton_editor_foot(void)
{
    return (g_skeleton_editor.tab == CLI_SKELETON_EDITOR_GRAPH) ? CLI_SKELETON_EDITOR_GRAPH
                                                                : CLI_SKELETON_EDITOR_DOPESHEET;
}

void skeleton_editor_foot_read(void)
{
    if (skeleton_editor_foot() == CLI_SKELETON_EDITOR_GRAPH)
    {
        skeleton_editor_graph_read();
        return;
    }
    skeleton_editor_sheet_read();
}

void cli_skeleton_rows_locked(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int foot = skeleton_editor_foot();
    editor->locked[foot] = !editor->locked[foot];
    skeleton_editor_foot_read();
}

void cli_skeleton_rows_refreshed(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int foot = skeleton_editor_foot();
    const int locked = editor->locked[foot];
    editor->locked[foot] = 0;
    skeleton_editor_foot_read();
    editor->locked[foot] = locked;
}

unsigned long long cli_skeleton_rows_selected(const CliSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int graph = skeleton_editor_foot() == CLI_SKELETON_EDITOR_GRAPH;
    unsigned long long line = 0ULL;
    for (unsigned int at = graph ? editor->graph_rows : editor->sheet_rows; at > 0u; at -= 1u)
    {
        const unsigned int kind = graph ? editor->graph[at - 1u].kind : editor->sheet[at - 1u].kind;
        const unsigned int found = graph ? editor->graph[at - 1u].line : editor->sheet[at - 1u].line;
        line = (kind == REDDO2D_DOPESHEET_RECORD) ? (unsigned long long)found : line;
    }
    return line;
}

void cli_skeleton_rows_all(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int anchor = editor->graph_anchor;
    const int anchored = (anchor < editor->graph_rows) && (editor->graph[anchor].kind == REDDO2D_DOPESHEET_TIMELINE) &&
                         (editor->graph[anchor].shown != 0u);
    int whole = 1;
    for (unsigned int at = 0u; anchored && (at < editor->graph[anchor].keys); at += 1u)
    {
        whole = whole && (editor->graph_keys[editor->graph[anchor].first_key + at].selected != 0u);
    }
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[row];
        const int taken = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u) &&
                          (!anchored || whole || (row == anchor));
        for (unsigned int at = 0u; taken && (at < curve->keys); at += 1u)
        {
            editor->selection[count] = editor->graph_keys[curve->first_key + at].line;
            count += 1u;
        }
    }
    editor->selections = count;
    skeleton_editor_selection_sorted();
}
