// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_carry.c: Shift of Spine. Alt in a drag of keys moves the keys after the moved keys with them. Only
// a timeline with a moved key changes, and its keys after its first moved key move. They stay out of the selection
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

// The order of two keys of the take for Shift: by timeline, then by time. Each word holds the timeline of the key
// above the place of the key in the take
static int keys_carry_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    // the low half of a word is the place of a key, far inside an unsigned int
    const double one_time = skeleton_editor_keys_take()->entries[(unsigned int)(one & 0xFFFFFFFFULL)].time;
    const double other_time = skeleton_editor_keys_take()->entries[(unsigned int)(other & 0xFFFFFFFFULL)].time;
    const int timeline = ((one >> 32u) > (other >> 32u)) - ((one >> 32u) < (other >> 32u));
    return (timeline != 0) ? timeline : ((one_time > other_time) - (one_time < other_time));
}

// The timelines with a selected key, and the time of the first selected key of each, sorted by timeline
static unsigned long long s_keys_carry_words[R2D_SKELETON_EDITOR_SHEET_KEYS];
static unsigned int s_keys_carry_groups[R2D_SKELETON_EDITOR_SHEET_KEYS];
static double s_keys_carry_times[R2D_SKELETON_EDITOR_SHEET_KEYS];

// the place of the timeline `group` in the table of the `count` timelines with a selected key, REDDO2D_NONE where
// none has it
static unsigned int keys_carry_group_found(unsigned int group, unsigned int count)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int below = s_keys_carry_groups[middle] < group;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < count) && (s_keys_carry_groups[low] == group)) ? low : REDDO2D_NONE;
}

void skeleton_editor_keys_carry_found(void)
{
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = take->carried, .val = 0u, .bytes = sizeof(take->carried));
    unsigned int selected = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        s_keys_carry_words[selected] = ((unsigned long long)take->entries[at].group << 32u) | at;
        // a selected key adds its word, and another key adds nothing
        selected += (unsigned int)(take->entries[at].selected != 0u);
    }
    unsigned long long *const spare =
        (selected > 1u)
            ? g_platform_guard->temporary_buf_alloc((size_t)selected * sizeof(unsigned long long), g_skeleton_owner)
            : NULL;
    if ((selected > 1u) && (spare == NULL))
    {
        return;
    }
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_keys_carry_words, .bytes = sizeof(unsigned long long),
                         .scratch = spare, .count = selected, .order = keys_carry_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    // the first word of each timeline holds its first selected key
    unsigned int groups = 0u;
    for (unsigned int at = 0u; at < selected; at += 1u)
    {
        // the high half of a word is a timeline of the take, and the low half a place, each inside an unsigned int
        const unsigned int group = (unsigned int)(s_keys_carry_words[at] >> 32u);
        const unsigned int place = (unsigned int)(s_keys_carry_words[at] & 0xFFFFFFFFULL);
        const int first = (groups == 0u) || (s_keys_carry_groups[groups - 1u] != group);
        s_keys_carry_groups[groups] = group;
        s_keys_carry_times[groups] = take->entries[place].time;
        // the first key of a timeline adds the timeline, and each other key adds nothing
        groups += (unsigned int)first;
    }
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        const unsigned int group = keys_carry_group_found(entry->group, groups);
        const int after = (group != REDDO2D_NONE) && (entry->time > s_keys_carry_times[group]);
        // a key after the first selected key of its timeline gets the mark, where the selection does not hold it
        take->carried[at] = (unsigned char)(after && (entry->selected == 0u));
    }
}

void skeleton_editor_keys_carry_put(int carries)
{
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const int carried = take->carried[at] != 0u;
        // a key with the mark moves as `carries` gives, and each other key keeps its state
        take->entries[at].selected = carried ? (unsigned int)(carries != 0) : take->entries[at].selected;
    }
}
