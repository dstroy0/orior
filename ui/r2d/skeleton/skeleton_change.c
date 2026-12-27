// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_change.c: the changes of the setup of a skeleton, each one as a run of its text
#include "skeleton_change.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/constraint_order.h"
#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/text/text.h"
#include "skeleton_sorted.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that the two statements of a new attachment and a new skin add at most: six names and the words between
#define CHANGE_ATTACHMENT_ADDS ((6u * REDDO2D_CHAIN_BYTES) + 256u)
// the bytes that a write adds to the statement of a bone at most: each value with its key
#define CHANGE_BONE_ADDS 256u
// the bytes that the key `order` adds to a statement at most, with the line end of an open last line
#define CHANGE_ORDER_ADDS 16u
// The bytes of the longest block: the word `placeholder` and a blank, a chain, two line breaks and the end of the text.
// An event has the key `audio` with a second name, and each name can have its quotes
#define CHANGE_BLOCK_BYTES ((2u * REDDO2D_CHAIN_BYTES) + 32u)
// The bytes that an image adds at most. They are the chains of its `slot` and of its attachment, its name, and its
// `path`. The words and the numbers of both statements come with them
#define CHANGE_IMAGE_ADDS ((4u * REDDO2D_CHAIN_BYTES) + 256u)
// the bytes of a statement of the head past those of the text: its word, a name in quotes, and the line breaks
#define CHANGE_HEAD_ADDS (REDDO2D_CHAIN_BYTES + 16u)
// the bytes that Tint Black adds at most, for the `slot` and for each key
#define CHANGE_TINT_ADDS 256u
// the bytes that one key and its value add to a statement at most
#define CHANGE_KEY_ADDS 64u

// the cell of `run` of `room` bytes, and the line `out` over it. 1, or 0 where the pool has no room
static int change_begun(R2dSkeletonRun *run, embed_word room, VerbaLinea *out)
{
    run->cell = g_platform_guard->temporary_buf_alloc(room, run->owner);
    if (run->cell == EMBED_NULL)
    {
        return 0;
    }
    *out = mmgr_line_over(run->cell, room);
    return 1;
}

// the length of the text of `run`. A text under REDDO2D_FILE_BYTES alone reads as a skeleton, and it fits an unsigned
// int
static unsigned int change_length(const R2dSkeletonRun *run)
{
    return (unsigned int)run->length;
}

void r2d_skeleton_change_attachment(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeAttachment *const change = (R2dSkeletonChangeAttachment *)context;
    const unsigned int mesh = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                         .kind = REDDO2D_LINE_ATTACHMENT, .line = change->line);
    const int links = change->type == REDDO2D_ATTACHMENT_LINKEDMESH;
    VerbaLinea out;
    if ((links && (mesh == REDDO2D_NONE)) ||
        !change_begun(&change->run, (embed_word)change->run.length + CHANGE_ATTACHMENT_ADDS, &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit.attachment_made, Reddo2dEditCfg, .skeleton_read = skeleton, .options = change->type,
                   .text = change->run.text, .length = change_length(&change->run),
                   .slot = links ? skeleton->attachments[mesh].slot : change->slot, .attachment = mesh,
                   .bone = change->bone, .out = &out, .places_out = places, .lines_out = &line);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_change_bones(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeBones *const change = (R2dSkeletonChangeBones *)context;
    const R2dSkeletonBonesSet *const set = change->set;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(Reddo2dPose), change->run.owner);
    VerbaLinea out;
    if ((pose != EMBED_NULL) &&
        change_begun(&change->run, (embed_word)change->run.length + ((embed_word)set->count * CHANGE_BONE_ADDS), &out))
    {
        unsigned int changed[REDDO2D_BONES] = {0u};
        pose->skeleton = skeleton;
        for (unsigned int at = 0u; at < set->count; at += 1u)
        {
            if (set->bones[at] < skeleton->count.bones)
            {
                pose->bones[set->bones[at]].local = set->values[at];
                changed[set->bones[at]] = set->changed[at];
            }
        }
        unsigned int places[2] = {0u, 0u};
        const int made = EMBED_CALL(reddo2d_edit_bone.written, Reddo2dEditCfg, .text = change->run.text,
                                    .length = change_length(&change->run), .pose_read = pose, .changed_read = changed,
                                    .out = &out, .places_out = places);
        EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places,
                   .bytes = out.at, .line = made ? set->line : 0u);
    }
    if (pose != EMBED_NULL)
    {
        g_platform_guard->buf_release(pose, change->run.owner);
    }
}

void r2d_skeleton_change_order(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeOrder *const change = (R2dSkeletonChangeOrder *)context;
    const unsigned int count = skeleton->count.constraints;
    unsigned int order[REDDO2D_CONSTRAINTS] = {0u};
    const int resets = change->moved == REDDO2D_NONE;
    int ordered = count != 0u;
    if (resets && (change->folder != EMBED_NULL))
    {
        constraint_order_foldered(skeleton, change->folder, order);
    }
    else if (resets)
    {
        constraint_order_settled(skeleton, order);
    }
    else
    {
        constraint_order_read(skeleton, order);
        ordered = constraint_order_moved(order, count, change->moved, change->before);
    }
    VerbaLinea out;
    if (!ordered || !change_begun(&change->run, change->run.length + ((embed_word)count * CHANGE_ORDER_ADDS), &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    const int made =
        EMBED_CALL(reddo2d_edit_constraint.ordered, Reddo2dEditCfg, .skeleton_read = skeleton, .order_read = order,
                   .text = change->run.text, .length = change_length(&change->run), .out = &out, .places_out = places);
    // each statement keeps its line
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? skeleton->constraints[resets ? order[0] : change->moved].line : 0u);
}

// the place in the table of the node `node`, REDDO2D_NONE for a node that is no animation of `skeleton`
static unsigned int change_animation(const Reddo2dSkeleton *skeleton, unsigned int node)
{
    const int own = (REDDO2D_SKELETON_KIND(node) == REDDO2D_SKELETON_ANIMATION) &&
                    (REDDO2D_SKELETON_INDEX(node) < skeleton->count.animations);
    return own ? REDDO2D_SKELETON_INDEX(node) : REDDO2D_NONE;
}

void r2d_skeleton_change_cleaned(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeNodes *const change = (R2dSkeletonChangeNodes *)context;
    unsigned long long picked[REDDO2D_ANIMATIONS / 64u] = {0ULL};
    _Static_assert((REDDO2D_ANIMATIONS % 64u) == 0u, "skeleton_change.c: the bits of the animations fill their words");
    for (unsigned int node = 0u; node < change->count; node += 1u)
    {
        const unsigned int at = change_animation(skeleton, change->nodes[node]);
        picked[(at != REDDO2D_NONE) ? (at / 64u) : 0u] |= (at != REDDO2D_NONE) ? (1ULL << (at % 64u)) : 0ULL;
    }
    PlatformText out;
    platform_text_begun(&out, REDDO2D_FILE_BYTES, platform_owner_place(change->run.owner), PLATFORM_TIER_MOVABLE);
    unsigned int places[2] = {0u, 0u};
    PlatformArray *const pieces =
        EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &change->run, .way = REDDO2D_PIECES_GO);
    const int made =
        EMBED_CALL(reddo2d_edit_tree.cleaned, Reddo2dEditTreeCfg, .skeleton_read = skeleton, .lines = change->run.lines,
                   .context = change->run.key, .animations_read = picked, .out = &out.line, .places_out = places,
                   .pieces_out = pieces, .owner = change->run.owner);
    (void)EMBED_CALL(r2d_skeleton_run.filled, R2dSkeletonRunCfg, .run = &change->run, .text_out = &out, .made = made);
}

// The statements at the sorted lines `lines` of the run, `count` of them, each with its line end, in a temporary cell
// of its owner. The bytes go into `bytes_out`. EMBED_NULL where a line does not read or the pool has no cell
static char *change_lines_taken(const R2dSkeletonRun *run, const unsigned int *lines, unsigned int count,
                                embed_word *bytes_out)
{
    // the statements grow through the reads, and thus they go onto the movable tier
    PlatformText said;
    platform_text_begun(&said, REDDO2D_FILE_BYTES, platform_owner_place(run->owner), PLATFORM_TIER_MOVABLE);
    int read = count != 0u;
    for (unsigned int at = 0u; read && (at < count); at += 1u)
    {
        read = EMBED_CALL(run->lines, Reddo2dSkeletonLinesCfg, .context = run->key, .first = lines[at],
                          .last = lines[at], .out = &said.line);
        mmgr_line_ch(&said.line, '\n');
    }
    read = read && (mmgr_line_ok(&said.line) != EMBED_FALSE);
    // a text under REDDO2D_FILE_BYTES fits an embed_word
    const embed_word bytes = read ? (embed_word)platform_text_size(&said) : 0u;
    char *cell = read ? g_platform_guard->temporary_buf_alloc(bytes + 1u, run->owner) : EMBED_NULL;
    if ((cell != EMBED_NULL) && !platform_text_read(&said, 0ULL, cell, bytes))
    {
        g_platform_guard->buf_release(cell, run->owner);
        cell = EMBED_NULL;
    }
    platform_text_ended(&said);
    *bytes_out = bytes;
    return cell;
}

// The statements at the sorted lines `lines`, `count` of them, with the value `word` for the key `key_word`. A `word`
// of EMBED_NULL takes the key out. With `attaches`, the statement of an attachment takes the keys of its type. Each
// statement is a piece of the run
static void change_lined(R2dSkeletonRun *run, const unsigned int *lines, unsigned int count, const char *key_word,
                         const char *word, int attaches)
{
    embed_word bytes = 0u;
    char *const cell = change_lines_taken(run, lines, count, &bytes);
    if (cell == EMBED_NULL)
    {
        return;
    }
    PlatformText out;
    platform_text_begun(&out, REDDO2D_FILE_BYTES, platform_owner_place(run->owner), PLATFORM_TIER_MOVABLE);
    PlatformArray *const pieces =
        EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = run, .way = REDDO2D_PIECES_RENAME);
    embed_word from = 0u;
    int put = 1;
    for (unsigned int at = 0u; put && (at < count); at += 1u)
    {
        // each statement of the cell has its line end
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = cell + from, .cap = bytes - from, .other = "\n");
        Reddo2dSkeletonPiece piece = {.line = lines[at], .out = 1u, .from = (embed_word)platform_text_size(&out)};
        // a statement is under REDDO2D_FILE_BYTES, and its length fits an unsigned int
        const Reddo2dEditCfg keyed = {.text = cell + from,
                                      .length = (unsigned int)length,
                                      .key_word = key_word,
                                      .value_word = word,
                                      .out = &out.line};
        // the edit of an attachment refuses each other statement before it writes
        put = (attaches && reddo2d_edit.attachment_keyed(&keyed)) || reddo2d_edit.keyed(&keyed);
        mmgr_line_ch(&out.line, '\n');
        piece.bytes = (embed_word)platform_text_size(&out) - piece.from;
        put = put && platform_array_appended(pieces, &piece);
        from += length + 1u;
    }
    const int whole = put && (mmgr_line_ok(&out.line) != EMBED_FALSE);
    if (EMBED_CALL(r2d_skeleton_run.filled, R2dSkeletonRunCfg, .run = run, .text_out = &out, .made = whole))
    {
        run->line = lines[0];
    }
    g_platform_guard->buf_release(cell, run->owner);
}

// The key `key_word` of the nodes of `change` as change_lined gives it. `line` gives the line of the statement of a
// node, and 0 for a node that does not take the key
static void change_noded(const Reddo2dSkeleton *skeleton, R2dSkeletonChangeNodes *change,
                         unsigned int (*line)(const Reddo2dSkeleton *skeleton, unsigned int node), const char *key_word,
                         const char *word)
{
    unsigned int *const lines = g_platform_guard->temporary_buf_alloc(
        ((embed_word)change->count + 1u) * EMBED_SIZEOF(unsigned int), change->run.owner);
    if (lines == EMBED_NULL)
    {
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < change->count; at += 1u)
    {
        lines[count] = line(skeleton, change->nodes[at]);
        count += (lines[count] != 0u) ? 1u : 0u;
    }
    // a skin and its attachments are in the order of their kinds, and the text has them in another one
    count = (count != 0u) ? EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = lines, .count = count,
                                       .owner = change->run.owner)
                          : 0u;
    change_lined(&change->run, lines, count, key_word, word, 1);
    g_platform_guard->buf_release(lines, change->run.owner);
}

// the line of the statement of the node `node`, 0 for a node that is no animation of `skeleton`
static unsigned int change_animation_line(const Reddo2dSkeleton *skeleton, unsigned int node)
{
    const unsigned int at = change_animation(skeleton, node);
    return (at != REDDO2D_NONE) ? skeleton->animations[at].line : 0u;
}

void r2d_skeleton_change_layered(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeNodes *const change = (R2dSkeletonChangeNodes *)context;
    const unsigned int lead = change_animation(skeleton, change->lead);
    if (lead != REDDO2D_NONE)
    {
        change_noded(skeleton, change, change_animation_line, "layered",
                     (skeleton->animations[lead].layered != 0u) ? EMBED_NULL : "true");
    }
}

// The line of the statement of the node `node`, with its property `Export` into `exports`. The line is 0 for a node
// of another kind than a skin, an attachment and an animation, and for one past its table
static unsigned int change_export_read(const Reddo2dSkeleton *skeleton, unsigned int node, int *exports)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const unsigned int at = REDDO2D_SKELETON_INDEX(node);
    *exports = 0;
    if ((kind == REDDO2D_SKELETON_SKIN) && (at < skeleton->count.skins))
    {
        *exports = skeleton->skins[at].exported != 0u;
        return skeleton->skins[at].line;
    }
    if ((kind == REDDO2D_NODE_ATTACHMENT) && (at < skeleton->count.attachments))
    {
        *exports = skeleton->attachments[at].value[REDDO2D_ATTACHMENT_EXPORT] != 0.0;
        return skeleton->attachments[at].line;
    }
    if ((kind == REDDO2D_SKELETON_ANIMATION) && (at < skeleton->count.animations))
    {
        *exports = skeleton->animations[at].exported != 0u;
        return skeleton->animations[at].line;
    }
    return 0u;
}

static unsigned int change_export_line(const Reddo2dSkeleton *skeleton, unsigned int node)
{
    int exports = 0;
    return change_export_read(skeleton, node, &exports);
}

void r2d_skeleton_change_exported(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeNodes *const change = (R2dSkeletonChangeNodes *)context;
    int exports = 0;
    if (change_export_read(skeleton, change->lead, &exports) != 0u)
    {
        change_noded(skeleton, change, change_export_line, "export", exports ? "false" : EMBED_NULL);
    }
}

void r2d_skeleton_change_rate(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeRate *const change = (R2dSkeletonChangeRate *)context;
    VerbaLinea out;
    // a number of one digit and its blank become up to ten bytes, and the statement `fps` adds one line
    if (!change_begun(&change->run, ((embed_word)change->run.length * 5u) + 64u, &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    const int made =
        EMBED_CALL(reddo2d_dopesheet_rate.rated, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .fps = change->fps,
                   .text = change->run.text, .length = change_length(&change->run), .out = &out, .lines_out = places);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? 1u : 0u);
}

void r2d_skeleton_change_block(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeBlock *const change = (R2dSkeletonChangeBlock *)context;
    R2dSkeletonRun *const run = &change->run;
    VerbaLinea out;
    if (!change_begun(run, CHANGE_BLOCK_BYTES, &out))
    {
        return;
    }
    // the last line of the text has no line end after it, and it is empty where the text ends with one
    unsigned long long length = 0ULL;
    unsigned long long units = 0ULL;
    // the lines of a text under REDDO2D_FILE_BYTES fit an unsigned int
    const unsigned int final = (unsigned int)run->total;
    char *const ended = (final != 0u) ? EMBED_CALL(r2d_skeleton_run.taken, R2dSkeletonRunCfg, .run = run, .line = final,
                                                   .last = final, .length_out = &length)
                                      : EMBED_NULL;
    if (ended == EMBED_NULL)
    {
        g_platform_guard->buf_release(run->cell, run->owner);
        run->cell = EMBED_NULL;
        return;
    }
    (void)EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = ended, .length = length, .units_out = &units);
    g_platform_guard->buf_release(ended, run->owner);
    const unsigned long long breaks = run->total - 1ULL;
    const int open = length != 0ULL;
    (void)mmgr_line_put_n(&out, "\n", open ? 1u : 0u);
    const embed_word opened = out.at;
    unsigned int before = 0u;
    const int made = EMBED_CALL(change->block_made, Reddo2dEditCfg, .skeleton_read = skeleton, .slot = change->slot,
                                .value_word = change->word, .out = &out, .lines_out = &before);
    // a line inside the text needs no line break before the block
    const int past = (before != 0u) && ((((unsigned long long)before - 1ULL) > breaks) ||
                                        ((((unsigned long long)before - 1ULL) == breaks) && open));
    before = past ? 0u : before;
    if (made && (before != 0u) && open)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = run->cell, .src = run->cell + opened, .bytes = out.at - opened);
        out.at -= opened;
    }
    const unsigned int places[2] = {before, before};
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int line = (before != 0u) ? before : (unsigned int)(breaks + (open ? 2ULL : 1ULL));
    if (before != 0u)
    {
        EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = run, .places_read = places, .bytes = out.at,
                   .line = made ? line : 0u);
        return;
    }
    run->ends[0] = (Position){breaks, units};
    run->ends[1] = run->ends[0];
    run->bytes = out.at;
    run->line = made ? line : 0u;
}

void r2d_skeleton_change_images(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeImages *const change = (R2dSkeletonChangeImages *)context;
    VerbaLinea out;
    // the bounds of the tables keep the count under 1024 images
    if ((change->count > REDDO2D_ATTACHMENTS) ||
        !change_begun(&change->run,
                      (embed_word)change->run.length + CHANGE_ATTACHMENT_ADDS + (change->count * CHANGE_IMAGE_ADDS),
                      &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit_image.made, Reddo2dEditCfg, .skeleton_read = skeleton, .text = change->run.text,
                   .length = change_length(&change->run), .words_read = change->words, .count = change->count,
                   .slot = change->slot, .bone = change->bone, .attachment = change->attachment,
                   .pose_read = change->pose_read, .x = change->x, .y = change->y, .out = &out, .places_out = places,
                   .lines_out = &line, .owner = change->run.owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_change_head(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeHead *const change = (R2dSkeletonChangeHead *)context;
    (void)skeleton;
    VerbaLinea out;
    // the line of the statement `skeleton` can go with a new statement, and it is no longer than the text
    if (!change_begun(&change->run, (embed_word)change->run.length + CHANGE_HEAD_ADDS, &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_edit_head.put, Reddo2dEditCfg, .text = change->run.text,
                                .length = change_length(&change->run), .key_word = change->key_word,
                                .value_word = change->word, .out = &out, .lines_out = places);
    unsigned int breaks = 0u;
    for (embed_word at = 0u; at < out.at; at += 1u)
    {
        // the jump ends on a line break, or past the end
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = out.out + at, .cap = out.at - at, .other = "\n");
        breaks += (at < out.at) ? 1u : 0u;
    }
    // the run has two lines at most, in the place of one
    change->moves = made ? ((int)breaks - 1) : 0;
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? places[0] : 0u);
}

void r2d_skeleton_change_tint(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeTint *const change = (R2dSkeletonChangeTint *)context;
    VerbaLinea out;
    if ((change->slot >= skeleton->count.slots) ||
        !change_begun(&change->run,
                      (embed_word)change->run.length + (((embed_word)skeleton->count.keys + 1u) * CHANGE_TINT_ADDS),
                      &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_dopesheet.tinted, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                .slot = change->slot, .tint = change->tint, .text = change->run.text,
                                .length = change_length(&change->run), .out = &out, .lines_out = places);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? skeleton->slots[change->slot].line : 0u);
}

void r2d_skeleton_change_word(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeWord *const change = (R2dSkeletonChangeWord *)context;
    if (((change->line == 0u) && (change->slot >= skeleton->count.slots)) ||
        ((change->attachment != REDDO2D_NONE) && (change->attachment >= skeleton->count.attachments)))
    {
        return;
    }
    const unsigned int line = (change->line != 0u) ? change->line : skeleton->slots[change->slot].line;
    char name[(2u * REDDO2D_CHAIN_BYTES) + 3u];
    VerbaLinea named = mmgr_line_over(name, EMBED_SIZEOF(name));
    if (change->attachment != REDDO2D_NONE)
    {
        statement_name_put(&named, skeleton->attachments[change->attachment].name);
    }
    (void)mmgr_line_finish(&named);
    const char *const shown = (change->attachment != REDDO2D_NONE) ? name : EMBED_NULL;
    const int keyed = change->key_word != EMBED_NULL;
    change_lined(&change->run, &line, 1u, keyed ? change->key_word : "attachment", keyed ? change->word : shown, 0);
}

// The statements of the picked records of `change` as one run, where the skeleton has `count` records. `keyed` writes
// them
static void change_keyed(const Reddo2dSkeleton *skeleton, R2dSkeletonChangeKeys *change, unsigned int count,
                         int (*keyed)(const Reddo2dEditCfg *))
{
    VerbaLinea out;
    if ((count != change->count) ||
        !change_begun(&change->run, (embed_word)change->run.length + ((embed_word)count * CHANGE_KEY_ADDS), &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    const int made =
        EMBED_CALL(keyed, Reddo2dEditCfg, .skeleton_read = skeleton, .text = change->run.text,
                   .length = change_length(&change->run), .vertex_picks = change->picks, .key_word = change->key_word,
                   .words_read = change->words, .out = &out, .places_out = places);
    const unsigned int line = (change->line != 0u) ? change->line : places[0];
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_change_boned(const Reddo2dSkeleton *skeleton, void *context)
{
    change_keyed(skeleton, (R2dSkeletonChangeKeys *)context, skeleton->count.bones, reddo2d_edit_bone.keyed);
}

void r2d_skeleton_change_slotted(const Reddo2dSkeleton *skeleton, void *context)
{
    change_keyed(skeleton, (R2dSkeletonChangeKeys *)context, skeleton->count.slots, reddo2d_edit_slots.keyed);
}

void r2d_skeleton_change_stepped(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeSteps *const change = (R2dSkeletonChangeSteps *)context;
    VerbaLinea out;
    // the statements change places, and the text gains one line end at most
    if ((change->bone >= skeleton->count.bones) || !change_begun(&change->run, change->run.length + 2u, &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    unsigned long long picks[REDDO2D_BONES / 64u];
    const int made =
        EMBED_CALL(reddo2d_edit_bones.stepped, Reddo2dEditCfg, .skeleton_read = skeleton, .bone = change->bone,
                   .keep = change->down, .vertex_picks = change->picks, .picks_out = picks, .text = change->run.text,
                   .length = change_length(&change->run), .out = &out, .places_out = places, .lines_out = &line);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = change->picks, .src = picks, .bytes = EMBED_SIZEOF(picks));
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &change->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_change_drawn(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChangeDrawn *const change = (R2dSkeletonChangeDrawn *)context;
    if (skeleton->count.slots != change->slots)
    {
        return;
    }
    const Reddo2dEditCfg values = {.skeleton_read = skeleton, .order_read = change->order};
    if (EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = &change->run, .way = REDDO2D_PIECES_ORDER,
                   .edit = reddo2d_edit_slots.ordered, .values_read = &values))
    {
        change->run.line = change->line;
    }
}

void r2d_skeleton_change_stated(const EachTextLengthCfg *args)
{
    R2dSkeletonChangeLine *const change = (R2dSkeletonChangeLine *)args->context;
    const char *const end = args->text + args->length;
    const char *const from = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = args->text,
                                        .end = end, .lines = change->line);
    if (from == EMBED_NULL)
    {
        return;
    }
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int length =
        (unsigned int)(EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = from, .end = end) - from);
    VerbaLinea out = mmgr_line_over(change->put, EMBED_SIZEOF(change->put));
    if (!EMBED_CALL(reddo2d_edit.written, Reddo2dEditCfg, .text = from, .length = length, .values_read = change->values,
                    .changed = change->changed, .out = &out))
    {
        return;
    }
    change->length = out.at;
    change->units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = from, .size = length);
    change->differs = (out.at != length) ||
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = change->put, .other = from, .bytes = length) != 0);
}
