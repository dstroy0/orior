// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_keys.c: the keys and the typed text of the skeleton editor, with the hotkeys of Spine. A key that edits
// a text does nothing over the view, and the text under the view stays as it is. An open field of the bar takes each
// key and each typed text first
#include "skeletonview_internal.h"

unsigned int skeletonview_key(const WorkCfg *args)
{
    if (EMBED_CALL(cli_skeleton_field.key, CliSkeletonEditorCfg, .name = args->name))
    {
        return WORK_TAKEN;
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
    static const char *const s_edits[6] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab", "Escape"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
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
    const int keys = (args->length == 1ULL) && ((args->text[0] == 'k') || (args->text[0] == 'K'));
    return (keys && EMBED_CALL(cli_skeleton_key.changes, CliSkeletonEditorCfg, .key = NULL)) ? WORK_EDITED : WORK_TAKEN;
}
