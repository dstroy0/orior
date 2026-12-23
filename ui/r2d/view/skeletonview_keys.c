// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_keys.c: the keys and the typed text of the skeleton editor, with the hotkeys of Spine. A key that edits
// a text does nothing over the view, and the text under the view stays as it is. An open field of the bar takes each
// key and each typed text first. Space and Escape end the selection of a bone, and the Dopesheet then shows each row
#include "skeletonview_internal.h"

unsigned int skeletonview_deselected(const SkeletonviewCtx *args)
{
    (void)args;
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    // Space and Escape end the modes of Add to Skin and Set Parent, and in Edit Path they turn Edit Path off. Each
    // keeps the selection, as in Spine
    if (shown.skin_adding != 0u)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.skin_added, R2dSkeletonEditorCfg, .key = shown.key);
        return WORK_TAKEN;
    }
    if (shown.parenting != 0u)
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (shown.mesh.editing != 0u)
    {
        EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = shown.key);
        return WORK_TAKEN;
    }
    if (shown.path_editing != 0u)
    {
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    // the vertices of a selected mesh go first, and the mesh stays the selection
    if (EMBED_CALL(r2d_skeleton_vertices.emptied, R2dSkeletonEditorCfg, .key = shown.key))
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    // the statement of an animation selects no record
    const int animated =
        (shown.mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown.span != NULL) && (shown.span->line != 0u);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key,
               .line = animated ? (unsigned long long)shown.span->line : 1ULL);
    return WORK_CURSOR;
}

unsigned int skeletonview_key(const WorkCfg *args)
{
    const int fielded = EMBED_CALL(r2d_skeleton_field.key, R2dSkeletonEditorCfg, .name = args->name);
    if (fielded != 0)
    {
        return (fielded == 2) ? WORK_EDITED : WORK_TAKEN;
    }
    const unsigned int duplicated = EMBED_CALL(skeletonview_duplicate_key, SkeletonviewCtx, .work = args);
    if (duplicated != WORK_PASSED)
    {
        return duplicated;
    }
    const unsigned int resized = EMBED_CALL(skeletonview_resize_key, SkeletonviewCtx, .work = args);
    if (resized != WORK_PASSED)
    {
        return resized;
    }
    const int stepped = EMBED_CALL(r2d_skeleton_value.keyed, R2dSkeletonEditorCfg, .name = args->name);
    if (stepped != 0)
    {
        return (stepped == 2) ? WORK_EDITED : WORK_TAKEN;
    }
    const int deselects = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Space", .cap = 16ULL}) ||
                          cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL});
    if (deselects)
    {
        return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = args);
    }
    const int removes = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Delete", .cap = 16ULL}) ||
                        cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL});
    if (removes)
    {
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        if (shown.mesh.editing != 0u)
        {
            return EMBED_CALL(r2d_skeleton_mesh.deleted, R2dSkeletonEditorCfg, .key = shown.key) ? WORK_EDITED
                                                                                                 : WORK_TAKEN;
        }
        return EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_SHEET_KEYS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+H", .cap = 16ULL}))
    {
        EMBED_CALL(r2d_skeleton_hide.none, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+C", .cap = 16ULL}))
    {
        (void)EMBED_CALL(r2d_skeleton_clip.copied, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+X", .cap = 16ULL}))
    {
        return EMBED_CALL(r2d_skeleton_clip.cut, R2dSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+V", .cap = 16ULL}))
    {
        return EMBED_CALL(r2d_skeleton_clip.pasted, R2dSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Shift+L", .cap = 16ULL}))
    {
        return EMBED_CALL(r2d_skeleton_key.shown, R2dSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+A", .cap = 16ULL}))
    {
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        if (shown.tab == R2D_SKELETON_EDITOR_GRAPH)
        {
            EMBED_CALL(r2d_skeleton_rows.all, R2dSkeletonEditorCfg, .key = NULL);
        }
        else
        {
            EMBED_CALL(r2d_skeleton_sheet.all, R2dSkeletonEditorCfg, .key = NULL);
        }
        return WORK_TAKEN;
    }
    static const char *const s_edits[5] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_edits[at], .cap = 16ULL}))
        {
            return WORK_TAKEN;
        }
    }
    return WORK_PASSED;
}

unsigned int skeletonview_text_typed(const WorkCfg *args)
{
    if (EMBED_CALL(r2d_skeleton_field.typed, R2dSkeletonEditorCfg, .text = args->text, .length = args->length))
    {
        return WORK_TAKEN;
    }
    // The keys of Spine for its tools, in the order of the tools: C Rotate, V Translate, X Scale, Z Shear, then B Pose.
    // The bit 0x20 folds a capital letter to its small letter, and the fold of a byte stays inside a byte
    static const char s_tool_keys[R2D_SKELETON_TOOL_POSE + 1u] = {'c', 'v', 'x', 'z', 'b'};
    const char *const tool =
        (args->length == 1ULL)
            ? cellul.chr(&(CatenaFinitaCfg){
                  .src = s_tool_keys, .cap = sizeof(s_tool_keys), .byte = (unsigned char)(args->text[0] | 0x20)})
            : NULL;
    if (tool != NULL)
    {
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        // the place of the key in the table is the tool, at most 4
        EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = (unsigned int)(tool - s_tool_keys),
                   .axes = shown.axes);
        return WORK_TAKEN;
    }
    // P turns Set Parent on or off, and a path as the selection has it too
    if ((args->length == 1ULL) && ((args->text[0] == 'p') || (args->text[0] == 'P')))
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    const int keys = (args->length == 1ULL) && ((args->text[0] == 'k') || (args->text[0] == 'K'));
    return (keys && EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = NULL)) ? WORK_EDITED : WORK_TAKEN;
}
