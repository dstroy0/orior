// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_clipboard.c: the copy of the keys of an animation, and the paste of them onto the selected nodes. A paste
// first gives each key the nodes of its kind that take it, and then makes a new key for each of them
#include "skeleton_clipboard.h"

#include "../../../includes/reddo/reddo2d/dopesheet_edit.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "skeleton_held.h"
#include "skeleton_sorted.h"

// the place of a node that the skeleton has not, past each place of a node
#define CLIP_LOST 0xffffffu

int r2d_skeleton_clipboard_copied(const R2dSkeletonClipboardCfg *args)
{
    R2dSkeletonClipboard *const clip = args->clip;
    if (!clip->begun)
    {
        const unsigned int owner = platform_owner_place(args->owner);
        platform_array_begun(&clip->keys, EMBED_SIZEOF(Reddo2dDopesheetEntry), owner, PLATFORM_TIER_MOVABLE);
        platform_text_begun(&clip->text, REDDO2D_FILE_BYTES, owner, PLATFORM_TIER_MOVABLE);
        clip->begun = 1;
    }
    double first = 0.0;
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_held.read, R2dSkeletonHeldCfg, .key = args->key, .animation = args->animation,
                   .lines_read = args->lines_read, .lines_count = args->lines_count, .least_out = &first,
                   .keys_out = &clip->keys, .text_out = &clip->text);
    clip->first = (count != 0u) ? first : clip->first;
    // a read that found no key left the two as they were, and one that failed left other counts
    clip->count = (count != 0u) ? count : ((clip->keys.count == clip->count) ? clip->count : 0u);
    return count != 0u;
}

// The state of a paste: its parameters, the keys of the clipboard with their lines, and the sorted nodes of the keys
// with their count
typedef struct
{
    const R2dSkeletonClipboardCfg *args;
    const Reddo2dDopesheetEntry *keys;
    const char *text;
    const unsigned int *sources;
    unsigned int count;
} ClipPaste;

// The kind of REDDO2D_SKELETON_* of the record that a key of the timeline `timeline` can go onto, REDDO2D_NONE where
// the key stays on its own record
static unsigned int clip_kind(unsigned int timeline)
{
    const int bone = timeline <= REDDO2D_TIMELINE_SHEAR_Y;
    const int slot = (timeline >= REDDO2D_TIMELINE_ATTACHMENT) && (timeline <= REDDO2D_TIMELINE_RGB2);
    const unsigned int own = REDDO2D_TIMELINE_ATTACHED(timeline) ? REDDO2D_NODE_ATTACHMENT : REDDO2D_NONE;
    return bone ? REDDO2D_SKELETON_BONE : (slot ? REDDO2D_SKELETON_SLOT : own);
}

// a run of the nodes of one kind among sorted nodes, and their count
typedef struct
{
    const unsigned int *nodes;
    unsigned int count;
} ClipNodes;

// the nodes of the kind `kind` among the `count` sorted nodes at `nodes`
static ClipNodes clip_nodes(const unsigned int *nodes, unsigned int count, unsigned int kind)
{
    const unsigned int first =
        EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = nodes, .count = count,
                   .bytes = EMBED_SIZEOF(unsigned int), .name = REDDO2D_SKELETON_PLACE(kind, 0u));
    const unsigned int end =
        EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = nodes, .count = count,
                   .bytes = EMBED_SIZEOF(unsigned int), .name = REDDO2D_SKELETON_PLACE(kind + 1u, 0u));
    return (ClipNodes){.nodes = nodes + first, .count = end - first};
}

// The place of the node `node` in `nodes`, and their count where they have it not
static unsigned int clip_node_place(const ClipNodes *nodes, unsigned int node)
{
    const unsigned int place = EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = nodes->nodes,
                                          .count = nodes->count, .bytes = EMBED_SIZEOF(unsigned int), .name = node);
    return ((place < nodes->count) && (nodes->nodes[place] == node)) ? place : nodes->count;
}

// the node that the key `key` of the clipboard is on, and a place past each node of its kind where the skeleton has
// none
static unsigned int clip_source(const ClipPaste *paste, const Reddo2dDopesheetEntry *key)
{
    const unsigned int kind = clip_kind(key->timeline);
    const unsigned int node = EMBED_CALL(reddo2d_dopesheet_paste_source, Reddo2dDopesheetCfg,
                                         .skeleton_read = paste->args->skeleton, .text = paste->text, .pasted = key);
    return (node == REDDO2D_NONE) ? REDDO2D_SKELETON_PLACE(kind, CLIP_LOST) : node;
}

// The nodes of `targets` that take a key of the node `source`, one of the nodes `sources` of the keys of its kind. A
// run of no node keeps the key on its own record. `left` is 1 where no node takes the key
static ClipNodes clip_targets(const ClipNodes *sources, const ClipNodes *targets, unsigned int source, int *left)
{
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < targets->count; at += 1u)
    {
        // a node that gave keys adds 1, and each other node 0
        held += (unsigned int)(clip_node_place(sources, targets->nodes[at]) < sources->count);
    }
    const ClipNodes own = {.nodes = EMBED_NULL, .count = 0u};
    *left = 0;
    if ((sources->count == 1u) && (targets->count != 0u))
    {
        return *targets;
    }
    if (held == targets->count)
    {
        // a record that the skeleton has not takes no key
        *left = REDDO2D_SKELETON_INDEX(source) == CLIP_LOST;
        return own;
    }
    const unsigned int place = clip_node_place(sources, source);
    *left = place >= targets->count;
    return *left ? own : (ClipNodes){.nodes = targets->nodes + place, .count = 1u};
}

// the new keys of the paste, one for each key of the clipboard and each node that takes it: their count, 0 with no room
static unsigned int clip_keys_pasted(const ClipPaste *paste)
{
    const R2dSkeletonClipboardCfg *const args = paste->args;
    unsigned int made = 0u;
    for (unsigned int at = 0u; at < args->clip->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const key = &paste->keys[at];
        const unsigned int kind = clip_kind(key->timeline);
        ClipNodes onto = {.nodes = EMBED_NULL, .count = 0u};
        int left = 0;
        if (kind != REDDO2D_NONE)
        {
            const ClipNodes from = clip_nodes(paste->sources, paste->count, kind);
            const ClipNodes targets = clip_nodes(args->nodes_read, args->nodes_count, kind);
            onto = clip_targets(&from, &targets, clip_source(paste, key), &left);
        }
        // a key on its own record goes once
        const unsigned int times = left ? 0u : ((onto.count != 0u) ? onto.count : 1u);
        for (unsigned int each = 0u; each < times; each += 1u)
        {
            Reddo2dDopesheetEntry put;
            const int answer = EMBED_CALL(reddo2d_dopesheet.onto, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton,
                                          .animation = args->at, .text = paste->text, .pasted = key,
                                          .node = (onto.count != 0u) ? onto.nodes[each] : REDDO2D_NONE,
                                          .text_to = args->text_out, .entries_out = &put);
            const int takes = answer != REDDO2D_DOPESHEET_LEFT;
            if (takes && ((answer == 0) || !platform_array_appended(args->keys_out, &put)))
            {
                return 0u;
            }
            made += (unsigned int)takes;
        }
    }
    return made;
}

unsigned int r2d_skeleton_clipboard_pasted(const R2dSkeletonClipboardCfg *args)
{
    R2dSkeletonClipboard *const clip = args->clip;
    if (clip->count == 0u)
    {
        return 0u;
    }
    Reddo2dDopesheetEntry *const keys = dopesheet_array_copied(&clip->keys, args->owner);
    unsigned int *const sources =
        g_platform_guard->temporary_buf_alloc((embed_word)clip->count * EMBED_SIZEOF(unsigned int), args->owner);
    ClipPaste paste = {.args = args, .keys = keys, .text = platform_text_bytes(&clip->text), .sources = sources};
    unsigned int made = 0u;
    if ((keys != EMBED_NULL) && (sources != EMBED_NULL) && (paste.text != EMBED_NULL))
    {
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < clip->count; at += 1u)
        {
            sources[count] = clip_source(&paste, &keys[at]);
            // a key that stays on its own record adds nothing
            count += (clip_kind(keys[at].timeline) != REDDO2D_NONE) ? 1u : 0u;
        }
        paste.count = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = sources, .count = count,
                                 .owner = args->owner);
        made = clip_keys_pasted(&paste);
    }
    if (sources != EMBED_NULL)
    {
        g_platform_guard->buf_release(sources, args->owner);
    }
    if (keys != EMBED_NULL)
    {
        g_platform_guard->buf_release(keys, args->owner);
    }
    return made;
}
