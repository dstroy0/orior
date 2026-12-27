// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_keys.c: the keys and the typed text of the skeleton editor, with the hotkeys of Spine. A key that edits
// a text does nothing over the view, and the text under the view stays as it is. An open field of the bar takes each
// key and each typed text first. Space and Escape end the selection of a bone, and the Dopesheet then shows each row
#include "../r2d_text.h"
#include "skeletonview_internal.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

unsigned int skeletonview_selection_ended(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    EMBED_CALL(r2d_skeleton_tree.deselected, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    // the statement of an animation selects no record
    const int animated =
        (shown->mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown->span != EMBED_NULL) && (shown->span->line != 0u);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key,
               .line = animated ? (unsigned long long)shown->span->line : 1ULL);
    return WORK_CURSOR;
}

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
    if (shown.weights.mode != R2D_SKELETON_WEIGHTS_IDLE)
    {
        // the end of Bind binds the bones that it holds
        const int binds = shown.weights.mode != R2D_SKELETON_WEIGHTS_WELDING;
        return EMBED_CALL(r2d_skeleton_weights.acted, R2dSkeletonEditorCfg, .key = shown.key,
                          .at = binds ? R2D_SKELETON_WEIGHTS_BIND : R2D_SKELETON_WEIGHTS_ACTIONS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (shown.choosing != R2D_SKELETON_CHOOSE_NONE)
    {
        EMBED_CALL(r2d_skeleton_choose.ended, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (shown.parenting != 0u)
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (shown.mesh.editing != 0u)
    {
        EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = shown.key);
        return WORK_TAKEN;
    }
    if (shown.path_editing != 0u)
    {
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    // the vertices of a selected mesh go first, and the mesh stays the selection
    if (EMBED_CALL(r2d_skeleton_weights.emptied, R2dSkeletonEditorCfg, .key = EMBED_NULL) ||
        EMBED_CALL(r2d_skeleton_vertices.emptied, R2dSkeletonEditorCfg, .key = shown.key))
    {
        return WORK_TAKEN;
    }
    return EMBED_CALL(skeletonview_selection_ended, SkeletonviewCtx, .shown = &shown);
}

// The selection `which` selected again, a group from 0 or a step of R2D_SKELETON_SELECT_*. The row of its statement
// takes the pick, as a press on the row gives it, and then its bones and its vertices
static unsigned int keys_selected(const WorkCfg *work, unsigned int which)
{
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
    const unsigned int row = EMBED_CALL(r2d_skeleton_select.found, R2dSkeletonEditorCfg, .at = which);
    if (row >= shown.rows)
    {
        return WORK_TAKEN;
    }
    const unsigned long long line = shown.tree[row].line;
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown.key, .line = line);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = line);
    EMBED_CALL(r2d_skeleton_select.put, R2dSkeletonEditorCfg, .key = shown.key);
    EMBED_CALL(skeletonview_row_followed, SkeletonviewCtx, .work = work, .shown = &shown, .laid = &laid);
    return WORK_CURSOR;
}

// The keys of Spine for the selection: Page Up and Page Down through its history, and Ctrl with a digit for a group.
// WORK_PASSED for another key
static unsigned int keys_selection(const WorkCfg *work)
{
    static const char *const s_groups[R2D_SKELETON_SELECT_GROUPS] = {"Mod+0", "Mod+1", "Mod+2", "Mod+3", "Mod+4",
                                                                     "Mod+5", "Mod+6", "Mod+7", "Mod+8", "Mod+9"};
    if (cellul.eq(&(CatenaFinitaCfg){.src = work->name, .other = "PageUp", .cap = 16ULL}))
    {
        return keys_selected(work, R2D_SKELETON_SELECT_BACK);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = work->name, .other = "PageDown", .cap = 16ULL}))
    {
        return keys_selected(work, R2D_SKELETON_SELECT_FORWARD);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_SELECT_GROUPS; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = work->name, .other = s_groups[at], .cap = 16ULL}))
        {
            EMBED_CALL(r2d_skeleton_select.stored, R2dSkeletonEditorCfg, .at = at);
            return WORK_TAKEN;
        }
    }
    return WORK_PASSED;
}

unsigned int skeletonview_key(const WorkCfg *args)
{
    // Enter in the field of Split puts its number and splits at once
    const unsigned int split = EMBED_CALL(skeletonview_split_key, SkeletonviewCtx, .work = args);
    if (split != WORK_PASSED)
    {
        return split;
    }
    // Enter in the field of Rename puts the name
    const unsigned int edited = EMBED_CALL(skeletonview_tree_edit_key, SkeletonviewCtx, .work = args);
    if (edited != WORK_PASSED)
    {
        return edited;
    }
    // F1 shows the image of the row under the pointer, as in Spine
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "F1", .cap = 8ULL) &&
        EMBED_CALL(r2d_skeleton_picture.asked, R2dSkeletonEditorCfg, .key = EMBED_NULL))
    {
        return WORK_TAKEN;
    }
    // Enter in the pane of Find and replace replaces, and Escape closes it
    const unsigned int replaced = EMBED_CALL(skeletonview_replace_key, SkeletonviewCtx, .work = args);
    if (replaced != WORK_PASSED)
    {
        return replaced;
    }
    // Enter in the search box of the tree selects the next match, and Escape clears the search
    const unsigned int sought = EMBED_CALL(skeletonview_search_key, SkeletonviewCtx, .work = args);
    if (sought != WORK_PASSED)
    {
        return sought;
    }
    const int fielded = EMBED_CALL(r2d_skeleton_field.key, R2dSkeletonEditorCfg, .name = args->name);
    if (fielded != 0)
    {
        return (fielded == 2) ? WORK_EDITED : WORK_TAKEN;
    }
    const unsigned int paned = EMBED_CALL(skeletonview_bone_pane_key, SkeletonviewCtx, .work = args);
    if (paned != WORK_PASSED)
    {
        return paned;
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
    const unsigned int weighed = EMBED_CALL(skeletonview_weights_key, SkeletonviewCtx, .work = args);
    if (weighed != WORK_PASSED)
    {
        return weighed;
    }
    const unsigned int pasted = EMBED_CALL(skeletonview_paste_key, SkeletonviewCtx, .work = args);
    if (pasted != WORK_PASSED)
    {
        return pasted;
    }
    const unsigned int barred = EMBED_CALL(skeletonview_tree_bar_key, SkeletonviewCtx, .work = args);
    if (barred != WORK_PASSED)
    {
        return barred;
    }
    const unsigned int selected = keys_selection(args);
    if (selected != WORK_PASSED)
    {
        return selected;
    }
    const int stepped = EMBED_CALL(r2d_skeleton_value.keyed, R2dSkeletonEditorCfg, .name = args->name);
    if (stepped != 0)
    {
        return (stepped == 2) ? WORK_EDITED : WORK_TAKEN;
    }
    const unsigned int ordered = EMBED_CALL(skeletonview_drawn_key, SkeletonviewCtx, .work = args);
    if (ordered != WORK_PASSED)
    {
        return ordered;
    }
    const int deselects = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Space", .cap = 16ULL}) ||
                          cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL});
    if (deselects)
    {
        return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = args);
    }
    // F puts the selection in the middle of the viewport, or the whole frame with no selection
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "F", .cap = 16ULL}))
    {
        R2dSkeletonEditorShown shown;
        SkeletonviewLaid laid;
        EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
        Position cursor = {0ULL, 0ULL};
        const int placed = EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = shown.key, .cursor = &cursor);
        EMBED_CALL(skeletonview_camera_framed, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid,
                   .lit = placed ? (cursor.line + 1ULL) : 0ULL);
        return WORK_TAKEN;
    }
    // Mod+F puts the zoom at 100%, and Mod+Shift+F fits the skeleton in the viewport
    const int actual = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+F", .cap = 16ULL});
    if (actual || cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Shift+F", .cap = 16ULL}))
    {
        R2dSkeletonEditorShown shown;
        SkeletonviewLaid laid;
        EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
        EMBED_CALL(skeletonview_camera_buttoned, SkeletonviewCtx, .laid = &laid, .start = actual);
        return WORK_TAKEN;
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
        // the selected keys of the Dopesheet go first, and with none the selected nodes of the tree
        return EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_SHEET_KEYS)
                   ? WORK_EDITED
                   : EMBED_CALL(skeletonview_tree_edit_hotkey, SkeletonviewCtx, .work = args);
    }
    // F2 renames the selected nodes of the tree, and Mod and D duplicates them
    const unsigned int begun = EMBED_CALL(skeletonview_tree_edit_hotkey, SkeletonviewCtx, .work = args);
    if (begun != WORK_PASSED)
    {
        return begun;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+H", .cap = 16ULL}))
    {
        EMBED_CALL(r2d_skeleton_hide.none, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }

    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+X", .cap = 16ULL}))
    {
        return EMBED_CALL(r2d_skeleton_clip.cut, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+V", .cap = 16ULL}))
    {
        return EMBED_CALL(r2d_skeleton_clip.pasted, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+Shift+L", .cap = 16ULL}))
    {
        return EMBED_CALL(r2d_skeleton_key.shown, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+A", .cap = 16ULL}))
    {
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        if (shown.tab == R2D_SKELETON_EDITOR_GRAPH)
        {
            EMBED_CALL(r2d_skeleton_rows.all, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        }
        else
        {
            EMBED_CALL(r2d_skeleton_sheet.all, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        }
        return WORK_TAKEN;
    }
    // Enter opens the search box of the tree
    const unsigned int searched = EMBED_CALL(skeletonview_search_hotkey, SkeletonviewCtx, .work = args);
    if (searched != WORK_PASSED)
    {
        return searched;
    }
    static const char *const s_edits[4] = {"Backspace", "Delete", "Tab", "Shift+Tab"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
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
    // a digit selects its group
    if ((args->length == 1ULL) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[0]}))
    {
        // a digit less the digit 0 is from 0 to 9
        return keys_selected(args, (unsigned int)(args->text[0] - '0'));
    }
    // The keys of Spine for its tools, in the order of the tools. They are C Rotate, V Translate, X Scale, Z Shear,
    // then B Pose, N Create and G Weights. The bit 0x20 folds a capital letter to its small letter, and the fold of a
    // byte stays inside a byte
    static const char s_tool_keys[R2D_SKELETON_TOOL_WEIGHTS + 1u] = {'c', 'v', 'x', 'z', 'b', 'n', 'g'};
    const char *const tool =
        (args->length == 1ULL)
            ? cellul.chr(&(CatenaFinitaCfg){
                  .src = s_tool_keys, .cap = EMBED_SIZEOF(s_tool_keys), .byte = (unsigned char)(args->text[0] | 0x20)})
            : EMBED_NULL;
    if (tool != EMBED_NULL)
    {
        R2dSkeletonEditorShown shown;
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
        // the place of the key in the table is the tool, at most 6
        EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = (unsigned int)(tool - s_tool_keys),
                   .axes = shown.axes);
        return WORK_TAKEN;
    }
    // P turns Set Parent on or off, and a path as the selection has it too
    if ((args->length == 1ULL) && ((args->text[0] == 'p') || (args->text[0] == 'P')))
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    const int keys = (args->length == 1ULL) && ((args->text[0] == 'k') || (args->text[0] == 'K'));
    return (keys && EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = EMBED_NULL)) ? WORK_EDITED
                                                                                                   : WORK_TAKEN;
}
