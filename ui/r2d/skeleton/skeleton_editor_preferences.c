// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_preferences.c: the floating Preferences of the skeleton editor. The pane holds the view settings of
// the Dopesheet. The editor keeps whether the pane is open, and its place in the view. A drag of its title moves it,
// and the release ends the drag
#include "skeleton_editor_internal.h"

void r2d_skeleton_preferences_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->preferences_open = !editor->preferences_open;
    editor->preferences_held = 0;
}

void r2d_skeleton_preferences_held(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->preferences_held = editor->preferences_open;
    editor->preferences_grip[0] = args->x;
    editor->preferences_grip[1] = args->y;
}

int r2d_skeleton_preferences_placed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->preferences_held)
    {
        return 0;
    }
    editor->preferences_place[0] = args->x;
    editor->preferences_place[1] = args->y;
    editor->preferences_placed = 1;
    return 1;
}
