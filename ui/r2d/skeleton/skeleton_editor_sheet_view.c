// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_sheet_view.c: the frames of the Dopesheet on show, as Spine navigates them. The view holds the
// column at its left edge and the count of columns across it. A count of 0 fits each frame and the end of the last.
// Column c of the view holds the frame c.
//
// The wheel over the ruler zooms the columns round the pointer. A right drag pans the columns left and right, and the
// rows up and down. While Current is on, the columns follow the frame on show in a playback. While Sync is on, the
// frames of the plot of the Graph follow the columns. A zoom or a pan of the plot moves the columns
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"

// The zoom of one turn of the wheel, and the most turns that one call takes. Then the fewest columns across the view
#define SHEET_ZOOM 1.1f
#define SHEET_TURNS 64
#define SHEET_LEAST 2.0f

// the columns of each frame and the end of the last
static float sheet_whole(const SkeletonEditor *editor)
{
    // the frames of an animation are a few thousand at most, far inside the places of a float
    return (float)(editor->span.frames + 1u);
}

// the columns across the view: its count, or each column where the count is 0 or more than each column
static float sheet_across(const SkeletonEditor *editor)
{
    const float whole = sheet_whole(editor);
    const float across = editor->sheet_view[1];
    return ((across > 0.0f) && (across < whole)) ? across : whole;
}

// the column `from` kept so that the view shows no column before 0 or past the end of the last frame
static float sheet_from_kept(const SkeletonEditor *editor, float from, float across)
{
    const float most = arith_max_f32(sheet_whole(editor) - across, 0.0f);
    return arith_min_f32(arith_max_f32(from, 0.0f), most);
}

void skeleton_editor_sheet_viewed(float *from_out, float *across_out)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const float across = sheet_across(editor);
    *from_out = sheet_from_kept(editor, editor->sheet_view[0], across);
    *across_out = across;
}

void skeleton_editor_sheet_current_kept(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    float from = 0.0f;
    float across = 0.0f;
    skeleton_editor_sheet_viewed(&from, &across);
    // a frame of an animation is a few thousand at most, far inside the places of a float
    const float at = (float)editor->at;
    const int outside = (at < from) || (at + 1.0f > from + across);
    editor->sheet_view[0] = (editor->sheet_current && outside) ? sheet_from_kept(editor, at, across) : from;
}

void r2d_skeleton_sheet_zoomed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    float from = 0.0f;
    float had = 0.0f;
    skeleton_editor_sheet_viewed(&from, &had);
    const int turns =
        (args->rows < -SHEET_TURNS) ? -SHEET_TURNS : ((args->rows > SHEET_TURNS) ? SHEET_TURNS : args->rows);
    const float whole = sheet_whole(editor);
    // a turn down zooms out, and so it puts more columns across the view
    const float asked = had * arith_pow_f32(SHEET_ZOOM, (float)turns);
    const float across = arith_min_f32(arith_max_f32(asked, SHEET_LEAST), whole);
    // the column under the pointer stays under it
    const float moved = args->x - ((args->x - from) * (across / had));
    editor->sheet_view[0] = sheet_from_kept(editor, moved, across);
    editor->sheet_view[1] = (across < whole) ? across : 0.0f;
}

void r2d_skeleton_sheet_pan_held(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    skeleton_editor_sheet_viewed(&editor->sheet_held[0], &editor->sheet_held[1]);
    editor->sheet_pressed[0] = args->x;
    editor->sheet_pressed[1] = args->y;
    editor->sheet_first_held = editor->sheet_first;
    editor->sheet_hold = 1;
}

int r2d_skeleton_sheet_panned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->sheet_hold)
    {
        return 0;
    }
    const float from = editor->sheet_held[0] - ((args->x - editor->sheet_pressed[0]) * editor->sheet_held[1]);
    editor->sheet_view[0] = sheet_from_kept(editor, from, editor->sheet_held[1]);
    // a move of the pointer is a few hundred rows at most, far inside an int
    const int rows = (int)arith_round_f32(args->y - editor->sheet_pressed[1]);
    const long long first = (long long)editor->sheet_first_held - (long long)rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    EMBED_CALL(r2d_skeleton_sheet.scrolled, R2dSkeletonEditorCfg, .at = (first < 0LL) ? 0u : (unsigned int)first);
    return 1;
}

void r2d_skeleton_sheet_current_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->sheet_current = !editor->sheet_current;
}

void r2d_skeleton_sheet_setting_turned(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_SETTINGS)
    {
        g_skeleton_editor.sheet_turned ^= 1u << args->at;
    }
    // Each setting of the tree changes its rows. Hide viewport skin bones changes the active bones and the pose too
    if (args->at >= R2D_SKELETON_SETTING_SKIN_ATTACHMENTS)
    {
        skeleton_editor_tree_read();
    }
    // Sync changes the rows of the Dopesheet and whether the Graph has rows. The settings of the skins change the keys
    // that each of them shows
    if ((args->at == R2D_SKELETON_SETTING_SYNC) || (args->at == R2D_SKELETON_SETTING_SKIN_ATTACHMENTS) ||
        (args->at == R2D_SKELETON_SETTING_VIEWPORT_SKIN))
    {
        skeleton_editor_sheet_read();
    }
    if (args->at == R2D_SKELETON_SETTING_VIEWPORT_SKIN)
    {
        skeleton_editor_changes_followed();
    }
}

void r2d_skeleton_sheet_setting_set(const R2dSkeletonEditorCfg *args)
{
    if ((args->at < R2D_SKELETON_SETTINGS) && (skeleton_editor_setting_on(args->at) != (args->on != 0)))
    {
        r2d_skeleton_sheet_setting_turned(args);
    }
}

void skeleton_editor_sync_viewed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_synced() || (editor->plot[2] <= 0.0f))
    {
        return;
    }
    // where nothing moved the plot, it holds the copies of the last call. An exact compare thus finds a move
    const int moved = (editor->plot[0] != editor->synced_plot[0]) || (editor->plot[2] != editor->synced_plot[1]);
    const float whole = sheet_whole(editor);
    const float asked = arith_min_f32(arith_max_f32(editor->plot[2], SHEET_LEAST), whole);
    editor->sheet_view[0] = moved ? sheet_from_kept(editor, editor->plot[0] + 0.5f, asked) : editor->sheet_view[0];
    editor->sheet_view[1] = moved ? ((asked < whole) ? asked : 0.0f) : editor->sheet_view[1];
    float from = 0.0f;
    float across = 0.0f;
    skeleton_editor_sheet_viewed(&from, &across);
    // a frame of the plot stands in the middle of its column
    editor->plot[0] = from - 0.5f;
    editor->plot[2] = across;
    editor->synced_plot[0] = editor->plot[0];
    editor->synced_plot[1] = editor->plot[2];
}

int skeleton_editor_setting_on(unsigned int at)
{
    return (((g_skeleton_editor.sheet_turned ^ R2D_SKELETON_SETTINGS_FIRST) >> at) & 1u) != 0u;
}
