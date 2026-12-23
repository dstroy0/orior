// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_separate.c: Separate of Spine for the bones in animate mode. With the check Translate, Scale or Shear
// on, the keys of that tool hold X and Y apart, for the active animation alone. A press changes the keys that each
// selected bone has, as one step of undo (dopesheet_separate.c). The check Alpha of a `slot` does the same for its
// color and its alpha.
//
// The keys of X and of Y in the text say that a bone has Separate on. A bone with no key of the tool has no such place
// in the text. The editor then holds the check, up to a change of the animation or of the file
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// A bit for each tool of each bone whose keys hold X and Y apart. Then 1 for each `slot` whose keys hold the color
// and the alpha apart. Last is the animation that they belong to
typedef struct
{
    unsigned int tools[REDDO2D_BONES];
    unsigned int faded[REDDO2D_SLOTS];
    char animation[REDDO2D_CHAIN_BYTES];
} SkeletonSeparate;

static SkeletonSeparate s_separate;

void skeleton_editor_separate_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_separate, .val = 0, .bytes = sizeof(s_separate));
}

void skeleton_editor_separate_read(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_separate.animation, .other = held->name,
                    .cap = REDDO2D_CHAIN_BYTES))
    {
        skeleton_editor_separate_cleared();
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_separate.animation, .src = held->name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    unsigned int apart[REDDO2D_BONES] = {0u};
    unsigned int joined[REDDO2D_BONES] = {0u};
    // for each `slot`, 1 for a key of the color with its alpha, and 2 for a key of one of them
    unsigned int colors[REDDO2D_SLOTS] = {0u};
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline);
        const unsigned int bone = REDDO2D_SKELETON_INDEX(key->target);
        if ((REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE) &&
            (bone < REDDO2D_BONES))
        {
            unsigned int *const bits = (SKELETON_EDITOR_AXIS(key->timeline) != 0u) ? apart : joined;
            bits[bone] |= 1u << tool;
        }
        const int color = (key->timeline >= REDDO2D_TIMELINE_RGBA) && (key->timeline <= REDDO2D_TIMELINE_RGB2);
        const int whole = (key->timeline == REDDO2D_TIMELINE_RGBA) || (key->timeline == REDDO2D_TIMELINE_RGBA2);
        if (color && (bone < REDDO2D_SLOTS))
        {
            // the target of a color key is a `slot`, and its place is that of the `slot`
            colors[bone] |= whole ? 1u : 2u;
        }
    }
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        s_separate.tools[bone] = (s_separate.tools[bone] & ~joined[bone]) | apart[bone];
    }
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        s_separate.faded[slot] = (colors[slot] != 0u) ? (colors[slot] >> 1u) : s_separate.faded[slot];
    }
}

unsigned int skeleton_editor_separate_tools(unsigned int bone)
{
    return (bone < REDDO2D_BONES) ? s_separate.tools[bone] : 0u;
}

int skeleton_editor_separate_faded(unsigned int slot)
{
    return (slot < REDDO2D_SLOTS) && (s_separate.faded[slot] != 0u);
}

// A press on a check: the `slot` of Alpha, REDDO2D_NONE for a check of a tool. Then come the tool, the bones that it
// changes, and 1 to hold the two parts apart. Last comes 1 where a key of the take changed
typedef struct
{
    unsigned int slot;
    unsigned int tool;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
    unsigned int separate;
    int changed;
} SeparatePress;

// the take of the body of the active animation of `skeleton`, with the keys of each bone of the press changed
static void separate_skeleton_used(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SeparatePress *const press = (SeparatePress *)text->context;
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    skeleton_editor_keys_body_taken(skeleton, context);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    const unsigned int bones = ((take->fps > 0.0) && (animation != REDDO2D_NONE)) ? skeleton->count.bones : 0u;
    const unsigned int length = take->length;
    int put = 1;
    for (unsigned int bone = 0u; put && (bone < bones); bone += 1u)
    {
        if (((press->picks[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL)
        {
            put = EMBED_CALL(reddo2d_dopesheet.separated, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                             .animation = animation, .bone = bone, .tool = press->tool, .separate = press->separate,
                             .entries = take->entries, .entries_count = take->count,
                             .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count,
                             .text_out = take->text, .length = take->length, .text_room = SKELETON_KEYS_BODY,
                             .length_out = &take->length, .owner = g_skeleton_owner);
        }
    }
    if ((bones != 0u) && (press->slot < skeleton->count.slots))
    {
        put =
            EMBED_CALL(reddo2d_dopesheet.faded, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                       .slot = press->slot, .separate = press->separate, .entries = take->entries,
                       .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                       .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                       .text_room = SKELETON_KEYS_BODY, .length_out = &take->length, .owner = g_skeleton_owner);
    }
    press->changed = put && (take->length != length);
}

// the skeleton of the text of the view read, and its keys changed. The read gives the text on to the use, which only
// reads it
static void separate_text_read(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = separate_skeleton_used, .context = (void *)args});
}

// The keys of the press changed in the text, as one step of undo. 1 where the text changed
static int separate_written(SeparatePress *press)
{
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    take->count = 0u;
    take->fps = 0.0;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = separate_text_read,
                     .context = press);
    return press->changed && skeleton_editor_keys_placed_written(VIEW_DRAG_NONE);
}

int r2d_skeleton_slot_separated(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int slot = g_skeleton_editor.slot_picked;
    if ((slot >= REDDO2D_SLOTS) || !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    SeparatePress press = {.slot = slot, .separate = (s_separate.faded[slot] == 0u) ? 1u : 0u};
    const int written = separate_written(&press);
    // a write that the view refuses leaves the check as it was
    s_separate.faded[slot] = (written || !press.changed) ? press.separate : s_separate.faded[slot];
    return written;
}

int r2d_skeleton_bone_keys_separated(const R2dSkeletonEditorCfg *args)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    if ((lead == REDDO2D_NONE) || (args->tool == REDDO2D_TOOL_ROTATE) || (args->tool >= REDDO2D_TOOLS) ||
        !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    const unsigned int bit = 1u << args->tool;
    SeparatePress press = {
        .slot = REDDO2D_NONE, .tool = args->tool, .separate = ((s_separate.tools[lead] & bit) == 0u) ? 1u : 0u};
    for (unsigned int bone = 0u; bone < skeleton_editor_bone_count(); bone += 1u)
    {
        const int takes = (bone == lead) || skeleton_editor_bone_picked(bone);
        // a truth is 1 or 0
        press.picks[bone / 64u] |= (unsigned long long)takes << (bone % 64u);
    }
    const int written = separate_written(&press);
    // a write that the view refuses leaves each check as it was
    for (unsigned int bone = 0u; (written || !press.changed) && (bone < REDDO2D_BONES); bone += 1u)
    {
        const unsigned int own = (((press.picks[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL) ? bit : 0u;
        s_separate.tools[bone] = (s_separate.tools[bone] & ~own) | ((press.separate != 0u) ? own : 0u);
    }
    return written;
}
