// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_clipboard.c: the clipboard of the keys, as the clipboard buttons of Spine give it. Copy keeps the
// selected keys of the active animation, each with its statement and its curve. Cut keeps them, then deletes them.
//
// Paste puts the kept keys into the active animation at the frame on show. Each key keeps its time from the first
// kept key. A key of the same timeline at that time goes. The pasted keys become the selection, and a paste is one
// step of undo (dopesheet_paste.c)
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// The clipboard: its keys and their count, the lines of their statements and their bytes, and the time of the first
// key. The lines of each key are at the place `from` of its record
typedef struct
{
    Reddo2dDopesheetEntry keys[CLI_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int count;
    char text[SKELETON_KEYS_BODY];
    unsigned int length;
    double first;
} SkeletonClipboard;

static SkeletonClipboard s_clipboard;

int cli_skeleton_clip_copied(const CliSkeletonEditorCfg *args)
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
    return 1;
}

int cli_skeleton_clip_cut(const CliSkeletonEditorCfg *args)
{
    (void)args;
    return cli_skeleton_clip_copied(&(CliSkeletonEditorCfg){.key = NULL}) &&
           EMBED_CALL(cli_skeleton_sheet.deleted, CliSkeletonEditorCfg, .at = CLI_SKELETON_EDITOR_SHEET_KEYS);
}

int cli_skeleton_clip_pasted(const CliSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonClipboard *const clipboard = &s_clipboard;
    if ((clipboard->count == 0u) || (g_skeleton_editor.mode != CLI_SKELETON_EDITOR_ANIMATE) ||
        !skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        take->entries[at].selected = 0u;
    }
    // a frame of an animation is far inside the places of a double
    const double start = (double)g_skeleton_editor.at / take->fps;
    int put = 1;
    for (unsigned int at = 0u; put && (at < clipboard->count); at += 1u)
    {
        put = EMBED_CALL(reddo2d_dopesheet.pasted, Reddo2dDopesheetCfg, .entries = take->entries,
                         .entries_count = take->count, .entries_room = CLI_SKELETON_EDITOR_SHEET_KEYS,
                         .entries_count_out = &take->count, .text = clipboard->text, .text_out = take->text,
                         .length = take->length, .text_room = SKELETON_KEYS_BODY, .length_out = &take->length,
                         .pasted = &clipboard->keys[at], .entry = at,
                         .seconds = start + (clipboard->keys[at].time - clipboard->first));
    }
    return put && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}
