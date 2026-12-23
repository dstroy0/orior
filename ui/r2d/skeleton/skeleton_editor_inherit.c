// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_inherit.c: Inherit of the bones in animate mode, as Spine keys it. A press on a check there is a
// change that no key holds, and the viewport shows it. Auto Key keys it at once, and K keys it with the other changes.
//
// The row of Inherit has a key button in animate mode, which keys what each selected bone inherits. The button shows
// red where a key stands at the frame on show, orange where a change waits for a key, and green else.
//
// A read of the Dopesheet gives the `inherit` keys of the active animation. What a bone inherits at a frame comes from
// its last key up to that frame, or else from its setup pose
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// an `inherit` key of the active animation: its bone, its frame, its place in the text order, and its code
typedef struct
{
    unsigned int bone;
    unsigned int frame;
    unsigned int place;
    unsigned int inherit;
} InheritKey;

// First come the keys, sorted by their bone and their frame, with their count. Then come the bits of the bones with a
// change, and the code of each change. Last come the bits of the bones that the next put of keys keys
typedef struct
{
    InheritKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    unsigned long long changed[REDDO2D_POSE_BONE_WORDS];
    unsigned int change[REDDO2D_BONES];
    unsigned long long keying[REDDO2D_POSE_BONE_WORDS];
} SkeletonInherit;

static SkeletonInherit s_inherit;

// 1 where the bits `bits` hold the bone `bone`
static int inherit_bit(const unsigned long long *bits, unsigned int bone)
{
    return ((bits[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL;
}

// the order of two keys, by their bone, then their frame, then their place in the text
static int inherit_key_order(const void *left, const void *right)
{
    const InheritKey *const one = (const InheritKey *)left;
    const InheritKey *const other = (const InheritKey *)right;
    const unsigned int mine[3] = {one->bone, one->frame, one->place};
    const unsigned int theirs[3] = {other->bone, other->frame, other->place};
    int order = 0;
    for (unsigned int at = 0u; (order == 0) && (at < 3u); at += 1u)
    {
        order = (mine[at] < theirs[at]) ? -1 : ((mine[at] > theirs[at]) ? 1 : 0);
    }
    return order;
}

void skeleton_editor_inherit_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonInherit *const inherit = &s_inherit;
    inherit->key_count = 0u;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline != REDDO2D_TIMELINE_INHERIT)
        {
            continue;
        }
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const unsigned int frame = (unsigned int)((key->time * skeleton->fps) + 0.5);
        // the value is a code of REDDO2D_INHERIT_*, a small whole number
        inherit->keys[count] =
            (InheritKey){REDDO2D_SKELETON_INDEX(key->target), frame, at, (unsigned int)key->value[0]};
        count += 1u;
    }
    InheritKey *const spare =
        (count > 1u) ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(InheritKey), g_skeleton_owner)
                     : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = inherit->keys, .bytes = sizeof(InheritKey), .scratch = spare,
                         .count = count, .order = inherit_key_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    inherit->key_count = ((count > 1u) && (spare == NULL)) ? 0u : count;
}

// The count of the sorted keys up to the frame `frame` of the bone `bone`, from a binary search. The keys of each bone
// before it count too
static unsigned int inherit_keys_before(unsigned int bone, unsigned int frame)
{
    unsigned int low = 0u;
    unsigned int high = s_inherit.key_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const InheritKey *const key = &s_inherit.keys[middle];
        const int before = (key->bone < bone) || ((key->bone == bone) && (key->frame <= frame));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

int skeleton_editor_inherit_animates(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
}

// the last key of the bone `bone` up to the frame on show in animate mode, or NULL
static const InheritKey *inherit_key(unsigned int bone)
{
    const unsigned int before =
        skeleton_editor_inherit_animates() ? inherit_keys_before(bone, g_skeleton_editor.at) : 0u;
    const InheritKey *const key = (before != 0u) ? &s_inherit.keys[before - 1u] : NULL;
    return ((key != NULL) && (key->bone == bone)) ? key : NULL;
}

unsigned int skeleton_editor_inherit_shown(unsigned int bone, unsigned int setup)
{
    const InheritKey *const key = inherit_key(bone);
    const unsigned int held = (key != NULL) ? key->inherit : setup;
    // a change shows in animate mode alone
    const int changed = skeleton_editor_inherit_animates() && inherit_bit(s_inherit.changed, bone);
    return changed ? s_inherit.change[bone] : held;
}

unsigned int skeleton_editor_inherit_state(unsigned int bone)
{
    if (!skeleton_editor_inherit_animates() || (bone >= REDDO2D_BONES))
    {
        return R2D_SKELETON_EDITOR_KEY_OFF;
    }
    const InheritKey *const key = inherit_key(bone);
    const unsigned int keyed = ((key != NULL) && (key->frame == g_skeleton_editor.at)) ? R2D_SKELETON_EDITOR_KEY_KEYED
                                                                                       : R2D_SKELETON_EDITOR_KEY_NONE;
    return inherit_bit(s_inherit.changed, bone) ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
}

int skeleton_editor_inherit_held(void)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_POSE_BONE_WORDS; word += 1u)
    {
        any |= s_inherit.changed[word];
    }
    return any != 0ULL;
}

void skeleton_editor_inherit_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_inherit.changed, .val = 0, .bytes = sizeof(s_inherit.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_inherit.keying, .val = 0, .bytes = sizeof(s_inherit.keying));
}

void skeleton_editor_inherit_posed(Reddo2dPose *pose)
{
    for (unsigned int bone = 0u; bone < pose->skeleton->count.bones; bone += 1u)
    {
        Reddo2dPoseValues *const local = &pose->bones[bone].local;
        local->inherit = inherit_bit(s_inherit.changed, bone) ? s_inherit.change[bone] : local->inherit;
    }
}

void skeleton_editor_inherit_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inherit.keying, .src = s_inherit.changed,
               .bytes = sizeof(s_inherit.keying));
}

int skeleton_editor_inherit_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                unsigned int *any)
{
    int kept = 1;
    for (unsigned int bone = 0u; kept && (bone < skeleton->count.bones); bone += 1u)
    {
        if (!inherit_bit(s_inherit.keying, bone))
        {
            continue;
        }
        *any = 1u;
        kept = EMBED_CALL(reddo2d_dopesheet.inherited, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                          .animation = animation, .bone = bone, .inherit = s_inherit.change[bone],
                          .frame = g_skeleton_editor.at, .entries = take->entries, .entries_count = take->count,
                          .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count,
                          .text_out = take->text, .length = take->length, .text_room = SKELETON_KEYS_BODY,
                          .length_out = &take->length);
    }
    return kept;
}

void skeleton_editor_inherit_keyed(int written)
{
    for (unsigned int word = 0u; word < REDDO2D_POSE_BONE_WORDS; word += 1u)
    {
        s_inherit.changed[word] &= ~(written ? s_inherit.keying[word] : 0ULL);
        s_inherit.keying[word] = 0ULL;
    }
}

int skeleton_editor_inherit_changed(const unsigned long long *picks, const unsigned int *codes, int keys)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_inherit_animates())
    {
        return 0;
    }
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    const int keying = keys || (editor->auto_key != 0);
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        if (inherit_bit(picks, bone))
        {
            const unsigned long long bit = 1ULL << (bone % 64u);
            s_inherit.change[bone] = codes[bone];
            s_inherit.changed[bone / 64u] |= bit;
            s_inherit.keying[bone / 64u] |= keying ? bit : 0ULL;
        }
    }
    if (keying)
    {
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}
