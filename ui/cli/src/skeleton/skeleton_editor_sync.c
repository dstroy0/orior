// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_sync.c: Sync of the Dopesheet, as Spine does it. While Sync is on, the Dopesheet shows the rows of
// the curves on show in the Graph alone. Each read of the rows makes the Graph first. Then a table of the record and
// the timeline of each curve on show fills, and a sort puts it in order once. A binary search of it keeps or drops each
// key of the Dopesheet
#include "skeleton_editor_internal.h"

// the record and the timeline of each curve on show in the Graph, sorted, and their count
static unsigned long long s_sync_curves[CLI_SKELETON_GRAPH_ROWS];
static unsigned int s_sync_count = 0u;

// the record of the place `target` in the high half and the timeline in the low half
#define SYNC_PAIR(target_, timeline_) ((((unsigned long long)(target_)) << 32u) | (unsigned long long)(timeline_))

int skeleton_editor_synced(void)
{
    return skeleton_editor_setting_on(CLI_SKELETON_SETTING_SYNC);
}

void skeleton_editor_sync_found(const Reddo2dSkeleton *skeleton)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const row = &editor->graph[at];
        const int curve = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u);
        const unsigned int target = curve ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                       .skeleton_read = skeleton, .name = row->record)
                                          : REDDO2D_NONE;
        s_sync_curves[count] = SYNC_PAIR(target, row->timeline);
        count += (target != REDDO2D_NONE) ? 1u : 0u;
    }
    unsigned long long *const spare =
        (count > 1u)
            ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(unsigned long long), g_skeleton_owner)
            : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_sync_curves, .bytes = sizeof(unsigned long long),
                         .scratch = spare, .count = count, .order = skeleton_editor_word_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    // a table that no sort put in order keeps no curve, and so the Dopesheet shows no key
    s_sync_count = ((count > 1u) && (spare == NULL)) ? 0u : count;
}

int skeleton_editor_sync_kept(unsigned int target, unsigned int timeline)
{
    if (!skeleton_editor_synced())
    {
        return 1;
    }
    const unsigned long long pair = SYNC_PAIR(target, timeline);
    unsigned int low = 0u;
    unsigned int high = s_sync_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = s_sync_curves[middle] < pair;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return (low < s_sync_count) && (s_sync_curves[low] == pair);
}
