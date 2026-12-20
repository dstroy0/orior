// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_offset.c: Offset of Spine in a drag of keys. Ctrl and Alt in the drag move the selected keys inside
// the loop range (dopesheet_offset.c). Where the range has no two ends, they move inside the loop of the animation. The
// editor keeps the keys of the take at the press. Each move starts from them again, and thus a move adds a key at the
// loop once at most
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

// The keys of the take at the press, their count, and the length of the bytes of the take
typedef struct
{
    Reddo2dDopesheetEntry entries[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int count;
    unsigned int length;
} SkeletonOffsetKept;

static SkeletonOffsetKept s_offset_kept;

void skeleton_editor_offset_kept(void)
{
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    SkeletonOffsetKept *const kept = &s_offset_kept;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept->entries, .src = take->entries,
               .bytes = (size_t)take->count * sizeof(Reddo2dDopesheetEntry));
    kept->count = take->count;
    kept->length = take->length;
}

void skeleton_editor_offset_restored(void)
{
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    const SkeletonOffsetKept *const kept = &s_offset_kept;
    if (take->wrapped == 0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->entries, .src = kept->entries,
               .bytes = (size_t)kept->count * sizeof(Reddo2dDopesheetEntry));
    take->count = kept->count;
    take->length = kept->length;
    take->wrapped = 0;
}

int skeleton_editor_offset_wrapped(double shift)
{
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    take->wrapped = 1;
    unsigned int start = 0u;
    unsigned int end = 0u;
    const int ranged = skeleton_editor_loop_range(&start, &end) && (take->fps > 0.0);
    const double fps = (take->fps > 0.0) ? take->fps : 1.0;
    // a frame of an animation is far inside the places of a double
    return EMBED_CALL(reddo2d_dopesheet.offset, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                      .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                      .text_room = SKELETON_KEYS_BODY, .length_out = &take->length, .shift = shift,
                      .owner = g_skeleton_owner, .loop_from = ranged ? ((double)start / fps) : 0.0,
                      .loop_to = ranged ? ((double)end / fps) : 0.0);
}
