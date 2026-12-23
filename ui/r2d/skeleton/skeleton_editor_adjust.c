// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_adjust.c: Adjust of Spine in a drag of a bone in animate mode. While Adjust is on, a drag with
// Rotate, Translate or Scale changes selected keys. They are those of the timeline of its tool on each bone of the
// drag. Each key takes the change of the drag, and so the keys keep their distances (dopesheet_key.c).
//
// The first move takes the body of the active animation and keeps its keys. Each move starts from the kept keys
// again, and writes the body as one step of undo. A drag with no selected key on that timeline is a change that no key
// holds, as with Adjust off
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// The keys of the take at the first move of the drag, their count, and the length of the bytes of the take
typedef struct
{
    Reddo2dDopesheetEntry entries[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int count;
    unsigned int length;
} SkeletonAdjustKept;

static SkeletonAdjustKept s_adjust_kept;

// A move of Adjust: the change of the bones. Then whether the move is the first of the drag, and whether a key took the
// change
typedef struct
{
    const SkeletonEditorBones *set;
    int begun;
    int adjusted;
} SkeletonAdjustMove;

// The keys of the take from the kept keys, or from a new take of the body at the first move. Then the selected keys
// of the timeline of the tool on the bone take the change of the move
static void adjust_skeleton_used(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SkeletonAdjustMove *const move = (SkeletonAdjustMove *)text->context;
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    SkeletonAdjustKept *const kept = &s_adjust_kept;
    if (move->begun)
    {
        skeleton_editor_keys_body_taken(skeleton, context);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept->entries, .src = take->entries,
                   .bytes = (size_t)take->count * sizeof(Reddo2dDopesheetEntry));
        kept->count = take->count;
        kept->length = take->length;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->entries, .src = kept->entries,
               .bytes = (size_t)kept->count * sizeof(Reddo2dDopesheetEntry));
    take->count = kept->count;
    take->length = kept->length;
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    const unsigned int count = ((take->fps > 0.0) && (animation != REDDO2D_NONE)) ? move->set->count : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int adjusted =
            EMBED_CALL(reddo2d_dopesheet.adjusted, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                       .animation = animation, .bone = move->set->bones[at], .tool = g_skeleton_editor.tool,
                       .values_read = &move->set->values[at], .values_before = &move->set->from[at],
                       .entries = take->entries, .entries_count = take->count, .text_out = take->text,
                       .length = take->length, .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
        move->adjusted = move->adjusted || adjusted;
    }
}

// the skeleton of the text of the view read, and the keys of Adjust changed. The read gives the text on to the use,
// which only reads it
static void adjust_text_read(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = adjust_skeleton_used, .context = (void *)args});
}

int skeleton_editor_adjusted(const SkeletonEditorBones *set, unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    SkeletonAdjustMove move = {set, drag == VIEW_DRAG_BEGUN, 0};
    if ((editor->sheet_adjust == 0) || (editor->tool >= REDDO2D_TOOL_SHEAR) ||
        (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) || (editor->selections == 0u) ||
        (!move.begun && (s_adjust_kept.count == 0u)))
    {
        return 0;
    }
    if (move.begun)
    {
        take->count = 0u;
        take->fps = 0.0;
        s_adjust_kept.count = 0u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = adjust_text_read,
                     .context = &move);
    return move.adjusted && skeleton_editor_keys_placed_written(drag);
}
