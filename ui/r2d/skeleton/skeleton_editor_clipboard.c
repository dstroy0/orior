// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_clipboard.c: the clipboard of the keys, as the clipboard buttons of Spine give it. Copy keeps the
// selected keys of the active animation, each with its statement and its curve. Cut keeps them, then deletes them.
//
// Paste puts the kept keys into the active animation at the frame on show. Each key keeps its time from the first
// kept key. A key of the same timeline at that time goes. The pasted keys become the selection, and a paste is one
// step of undo (dopesheet_paste.c).
//
// A key of a bone transform goes onto the bone of the selection, as Spine pastes it. A key of the attachment or the
// color of a `slot` goes onto the `slot` of the selection. Each other key stays on its own record
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// The clipboard: its keys and their count, the lines of their statements and their bytes, and the time of the first
// key. The lines of each key are at the place `from` of its record
typedef struct
{
    Reddo2dDopesheetEntry keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int count;
    char text[SKELETON_KEYS_BODY];
    unsigned int length;
    double first;
} SkeletonClipboard;

static SkeletonClipboard s_clipboard;

// The kind of REDDO2D_SKELETON_* of the record that a key of the timeline `timeline` can go onto, REDDO2D_NONE where
// the key stays on its own record
static unsigned int clip_kind(unsigned int timeline)
{
    const int bone = timeline <= REDDO2D_TIMELINE_SHEAR_Y;
    const int slot = (timeline >= REDDO2D_TIMELINE_ATTACHMENT) && (timeline <= REDDO2D_TIMELINE_RGB2);
    return bone ? REDDO2D_SKELETON_BONE : (slot ? REDDO2D_SKELETON_SLOT : REDDO2D_NONE);
}

int r2d_skeleton_clip_copied(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    // the keys and the bytes that the copy keeps, counted before the clipboard changes
    unsigned int count = 0u;
    unsigned int bytes = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const int selected = take->entries[at].selected != 0u;
        // a selected key adds 1 and its bytes, and another key adds nothing
        count += (unsigned int)selected;
        bytes += selected ? take->entries[at].bytes : 0u;
    }
    if ((count == 0u) || (bytes > SKELETON_KEYS_BODY))
    {
        return 0;
    }
    SkeletonClipboard *const clipboard = &s_clipboard;
    clipboard->count = 0u;
    clipboard->length = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        if (entry->selected == 0u)
        {
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = clipboard->text + clipboard->length, .src = take->text + entry->from,
                   .bytes = entry->bytes);
        clipboard->keys[clipboard->count] = *entry;
        clipboard->keys[clipboard->count].from = clipboard->length;
        clipboard->length += entry->bytes;
        clipboard->count += 1u;
    }
    clipboard->first = take->least;
    // a paste takes the last copy, of keys or of transforms
    skeleton_editor_transforms_dropped();
    return 1;
}

int r2d_skeleton_clip_cut(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return r2d_skeleton_clip_copied(&(R2dSkeletonEditorCfg){.key = NULL}) &&
           EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_SHEET_KEYS);
}

int r2d_skeleton_clip_pasted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonClipboard *const clipboard = &s_clipboard;
    if ((clipboard->count == 0u) || (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_ANIMATE) ||
        !skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        take->entries[at].selected = 0u;
    }
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // a frame of an animation is far inside the places of a double
    const double start = (double)editor->at / take->fps;
    int put = 1;
    for (unsigned int at = 0u; put && (at < clipboard->count); at += 1u)
    {
        const unsigned int kind = clip_kind(clipboard->keys[at].timeline);
        const int onto =
            (kind != REDDO2D_NONE) && (kind == editor->sheet_selected_kind) && (editor->sheet_selected[0] != '\0');
        put = EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .entries = take->entries,
                         .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                         .entries_count_out = &take->count, .text = clipboard->text, .text_out = take->text,
                         .length = take->length, .text_room = SKELETON_KEYS_BODY, .length_out = &take->length,
                         .pasted = &clipboard->keys[at], .entry = at,
                         .seconds = start + (clipboard->keys[at].time - clipboard->first),
                         .record = onto ? editor->sheet_selected : NULL);
    }
    return put && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}
