// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_keys.c: the keys and the typed text of the skeleton editor, with the hotkeys of Spine. A key that edits
// a text does nothing over the view, and the text under the view stays as it is. An open field of the bar takes each
// key and each typed text first. Space and Escape end the selection of a bone, and the Dopesheet then shows each row
#include "skeletonview_internal.h"

unsigned int skeletonview_deselected(const SkeletonviewCtx *args)
{
    (void)args;
    CliSkeletonEditorShown shown;
    EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = &shown);
    // Space and Escape end the mode of Add to Skin, and in Edit Path they turn Edit Path off. Each keeps the selection,
    // as in Spine
    if (shown.skin_adding != 0u)
    {
        (void)EMBED_CALL(cli_skeleton_editor.skin_added, CliSkeletonEditorCfg, .key = shown.key);
        return WORK_TAKEN;
    }
    if (shown.path_editing != 0u)
    {
        EMBED_CALL(cli_skeleton_paths.turned, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    EMBED_CALL(cli_skeleton_bones.cleared, CliSkeletonEditorCfg, .key = NULL);
    // the statement of an animation selects no record
    const int animated =
        (shown.mode == CLI_SKELETON_EDITOR_ANIMATE) && (shown.span != NULL) && (shown.span->line != 0u);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key,
               .line = animated ? (unsigned long long)shown.span->line : 1ULL);
    return WORK_CURSOR;
}

unsigned int skeletonview_key(const WorkCfg *args)
{
    if (EMBED_CALL(cli_skeleton_field.key, CliSkeletonEditorCfg, .name = args->name))
    {
        return WORK_TAKEN;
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
        return EMBED_CALL(cli_skeleton_sheet.deleted, CliSkeletonEditorCfg, .at = CLI_SKELETON_EDITOR_SHEET_KEYS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+C", .cap = 16ULL}))
    {
        (void)EMBED_CALL(cli_skeleton_clip.copied, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+X", .cap = 16ULL}))
    {
        return EMBED_CALL(cli_skeleton_clip.cut, CliSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+V", .cap = 16ULL}))
    {
        return EMBED_CALL(cli_skeleton_clip.pasted, CliSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Shift+L", .cap = 16ULL}))
    {
        return EMBED_CALL(cli_skeleton_key.shown, CliSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+A", .cap = 16ULL}))
    {
        CliSkeletonEditorShown shown;
        EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = &shown);
        if (shown.tab == CLI_SKELETON_EDITOR_GRAPH)
        {
            EMBED_CALL(cli_skeleton_rows.all, CliSkeletonEditorCfg, .key = NULL);
        }
        else
        {
            EMBED_CALL(cli_skeleton_sheet.all, CliSkeletonEditorCfg, .key = NULL);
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
    if (EMBED_CALL(cli_skeleton_field.typed, CliSkeletonEditorCfg, .text = args->text, .length = args->length))
    {
        return WORK_TAKEN;
    }
    // The keys of Spine for its tools, in the order of the tools: C Rotate, V Translate, X Scale, Z Shear, then B Pose.
    // The bit 0x20 folds a capital letter to its small letter, and the fold of a byte stays inside a byte
    static const char s_tool_keys[CLI_SKELETON_TOOL_POSE + 1u] = {'c', 'v', 'x', 'z', 'b'};
    const char *const tool =
        (args->length == 1ULL)
            ? cellul.chr(&(CatenaFinitaCfg){
                  .src = s_tool_keys, .cap = sizeof(s_tool_keys), .byte = (unsigned char)(args->text[0] | 0x20)})
            : NULL;
    if (tool != NULL)
    {
        CliSkeletonEditorShown shown;
        EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = &shown);
        // the place of the key in the table is the tool, at most 4
        EMBED_CALL(cli_skeleton_editor.picked, CliSkeletonEditorCfg, .tool = (unsigned int)(tool - s_tool_keys),
                   .axes = shown.axes);
        return WORK_TAKEN;
    }
    const int keys = (args->length == 1ULL) && ((args->text[0] == 'k') || (args->text[0] == 'K'));
    return (keys && EMBED_CALL(cli_skeleton_key.changes, CliSkeletonEditorCfg, .key = NULL)) ? WORK_EDITED : WORK_TAKEN;
}
