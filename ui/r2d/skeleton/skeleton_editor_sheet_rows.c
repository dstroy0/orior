// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_sheet_rows.c: the records that the Dopesheet shows, as Spine chooses its bone rows. The selection
// holds the record whose statement holds the cursor of the text, as a press on a bone selects it. A cursor on the
// statement of an animation selects no record. A cursor on another line keeps the selection, as a press on a key
// keeps the selection of Spine.
//
// Unlocked, the Dopesheet shows the record of the selection alone, or each record with no selection. Lock keeps the
// record on show while the selection changes. The filters of the Dopesheet leave out each key of a timeline whose
// curves the mask leaves out (skeleton_editor_filter.c). While Sync is on, it shows the keys of the curves on show in
// the Graph alone (skeleton_editor_sync.c). Shift and Offset of its bar each turn on or off here
#include "skeleton_editor_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the place of the record on show while a read makes the rows, REDDO2D_NONE where each record shows
static unsigned int s_sheet_target = REDDO2D_NONE;

unsigned int skeleton_editor_statement_found(const Reddo2dSkeleton *skeleton, unsigned long long line)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        found = ((unsigned long long)skeleton->bones[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at)
                    : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        found = ((unsigned long long)skeleton->slots[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, at)
                    : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        found = ((unsigned long long)skeleton->constraints[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at)
                    : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.events; at += 1u)
    {
        found = ((unsigned long long)skeleton->events[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, at)
                    : found;
    }
    return found;
}

// the place of the record of the whole name `name` in `skeleton`, REDDO2D_NONE for an empty name or a lost record
static unsigned int sheet_record_found(const Reddo2dSkeleton *skeleton, const char *name)
{
    return (name[0] == '\0')
               ? REDDO2D_NONE
               : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
}

// the whole name of the record at the place `target` into `name`, empty for REDDO2D_NONE
static void sheet_record_put(const Reddo2dSkeleton *skeleton, unsigned int target, char *name)
{
    const Reddo2dDopesheetRow row = {REDDO2D_DOPESHEET_RECORD, target, REDDO2D_NONE, 0u, 0u, 0u, 0u};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name,
               .src = (target != REDDO2D_NONE) ? EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg,
                                                            .skeleton_read = skeleton, .row = &row)
                                               : "",
               .cap = REDDO2D_CHAIN_BYTES);
}

void skeleton_editor_sheet_target_found(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long line = skeleton_editor_cursor_line();
    editor->sheet_line = line;
    int animated = 0;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        animated |= (unsigned long long)skeleton->animations[at].line == line;
    }
    const unsigned int statement = skeleton_editor_statement_found(skeleton, line);
    const unsigned int kept = sheet_record_found(skeleton, editor->sheet_selected);
    const unsigned int selection = (statement != REDDO2D_NONE) ? statement : (animated ? REDDO2D_NONE : kept);
    const unsigned int target =
        editor->locked[R2D_SKELETON_EDITOR_DOPESHEET] ? sheet_record_found(skeleton, editor->sheet_record) : selection;
    sheet_record_put(skeleton, selection, editor->sheet_selected);
    editor->sheet_selected_kind = (selection != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(selection) : REDDO2D_NONE;
    sheet_record_put(skeleton, target, editor->sheet_record);
    s_sheet_target = target;
}

int skeleton_editor_sheet_key_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const unsigned int target = key->target;
    const unsigned int timeline = key->timeline;
    const Reddo2dDopesheetRow row = {REDDO2D_DOPESHEET_TIMELINE, target, timeline, 0u, 0u, 0u, 0u};
    // The draw order is of all the slots, and its record shows with one of them or with Draw Order as the selection
    const int related =
        (timeline == REDDO2D_TIMELINE_DRAWORDER) && ((REDDO2D_SKELETON_KIND(s_sheet_target) == REDDO2D_SKELETON_SLOT) ||
                                                     (g_skeleton_editor.group_picked == REDDO2D_TREE_DRAW_ORDER));
    const int shown = ((s_sheet_target == REDDO2D_NONE) || (target == s_sheet_target) || related) &&
                      skeleton_editor_sync_kept(target, timeline) && skeleton_editor_active_kept(skeleton, key);
    return shown && (skeleton_editor_filter_passed(skeleton, &row, 0u, R2D_SKELETON_EDITOR_DOPESHEET) ||
                     skeleton_editor_filter_passed(skeleton, &row, 1u, R2D_SKELETON_EDITOR_DOPESHEET));
}

void r2d_skeleton_sheet_shift_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.sheet_shift = !g_skeleton_editor.sheet_shift;
}

void r2d_skeleton_sheet_offset_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.sheet_offset = !g_skeleton_editor.sheet_offset;
}

void r2d_skeleton_sheet_adjust_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.sheet_adjust = !g_skeleton_editor.sheet_adjust;
}

int skeleton_editor_sheet_tracked(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long line = skeleton_editor_cursor_line();
    const int sheet = (editor->tab == R2D_SKELETON_EDITOR_DOPESHEET) || skeleton_editor_synced();
    if (!sheet || (editor->span.frames == 0u) || (line == editor->sheet_line))
    {
        return 0;
    }
    // a cursor on a key keeps the selection, and the rows stay as they are
    editor->sheet_line = line;
    // the line of a key of an animation is far inside an unsigned int
    if (skeleton_editor_line_named((unsigned int)line))
    {
        return 0;
    }
    skeleton_editor_sheet_read();
    return 1;
}
