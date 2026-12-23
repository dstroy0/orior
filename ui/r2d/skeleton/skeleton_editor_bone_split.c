// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone_split.c: Split of Spine for the selected bones, in setup mode alone. Its pane takes the number
// of bones, Nested and Fibonacci, and they stay for the next split. OK splits each selected bone with a length, as one
// step of undo (edit_bone_split.c). The bones stay the selection.
//
// The slider and the field stop at the most bones that fit. The new bones of a root always nest, and thus Nested stays
// on for one. A change of the selection closes the pane
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the number of bones of the first split, and the least number of a split
#define SPLIT_FIRST 4u
#define SPLIT_LEAST 2u
// the bytes that a new bone adds past its name: its numbers, its color, its icon and its checks
#define SPLIT_ADDS 640u
// the least length that has a hundredth after the round
#define SPLIT_LENGTH 0.005f

// The pane: whether it is open, the number of bones, the options, and the most bones that fit. Then come the bones that
// it opened for, and whether a press holds its slider
typedef struct
{
    int open;
    unsigned int count;
    unsigned int options;
    unsigned int most;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
    int held;
} BoneSplitPane;

// a read of the text for the most bones or for the split, with the bits of the bones in the new text
typedef struct
{
    SkeletonEditorRun run;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS];
} BoneSplitRead;

static BoneSplitPane s_split = {.count = SPLIT_FIRST};
static char s_split_text[R2D_SKELETON_FIELD_BYTES];

// the bits of the bone on show and of each selected bone into `picks`. 1 where one of them has a length
static int split_picks_read(unsigned long long *picks)
{
    const unsigned int lead = skeleton_editor_bone_lead();
    const unsigned int count = skeleton_editor_bone_count();
    int long_enough = 0;
    for (unsigned int at = 0u; (lead != REDDO2D_NONE) && (at < count); at += 1u)
    {
        const int takes = (at == lead) || skeleton_editor_bone_picked(at);
        // a truth is 1 or 0
        picks[at / 64u] |= (unsigned long long)takes << (at % 64u);
        long_enough = long_enough || (takes && (skeleton_editor_bone_length(at) >= SPLIT_LENGTH));
    }
    return long_enough;
}

// 1 where Split shows, with the bits of its bones in `picks`
static int split_offered(unsigned long long *picks)
{
    return split_picks_read(picks) && (g_skeleton_editor.slot_picked == REDDO2D_NONE) && skeleton_editor_new_offered();
}

// 1 while the pane stands open for the same bones. Another selection closes it
static int split_kept(void)
{
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    if (s_split.open && (!split_offered(picks) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = picks,
                                                              .other = s_split.picks, .bytes = sizeof(picks)) != 0)))
    {
        s_split.open = 0;
        s_split.held = 0;
    }
    return s_split.open;
}

// the options of the split, with Nested on for a root
static unsigned int split_options(void)
{
    return s_split.options |
           (skeleton_editor_bone_rooted(skeleton_editor_bone_lead()) ? (unsigned int)REDDO2D_SPLIT_NESTED : 0u);
}

// the number of bones on show: that of the user, or the most that fit
static unsigned int split_count(void)
{
    return (s_split.count < s_split.most) ? s_split.count : s_split.most;
}

static void split_text_read(const EachTextLengthCfg *args)
{
    BoneSplitRead *const read = (BoneSplitRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = read->use, .context = read});
}

// the most bones that fit, into the pane
static void split_most_found(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    s_split.most = EMBED_CALL(reddo2d_edit_bone.splits, Reddo2dEditCfg, .skeleton_read = skeleton,
                              .vertex_picks = s_split.picks, .options = split_options(), .owner = g_skeleton_owner);
}

static void split_most_read(void)
{
    BoneSplitRead read = {.use = split_most_found};
    s_split.most = 0u;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = split_text_read,
                     .context = &read);
}

// the run of the split in `skeleton`
static void split_made(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneSplitRead *const read = (BoneSplitRead *)context;
    // a text that changed since the last read of the tree splits nothing
    if (skeleton->count.bones != skeleton_editor_bone_count())
    {
        return;
    }
    // the bones and the new bones are REDDO2D_BONES at most
    const size_t room = (size_t)read->run.length + ((size_t)REDDO2D_BONES * (REDDO2D_CHAIN_BYTES + SPLIT_ADDS));
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell != NULL)
    {
        VerbaLinea out = mmgr_line_over(read->run.cell, room);
        unsigned int places[2] = {0u, 0u};
        unsigned int line = 0u;
        const int made = EMBED_CALL(reddo2d_edit_bone.split, Reddo2dEditCfg, .skeleton_read = skeleton, .poses = pose,
                                    .bone = skeleton_editor_bone_lead(), .count = split_count(),
                                    .options = split_options(), .vertex_picks = s_split.picks, .text = read->run.text,
                                    // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                    .length = (unsigned int)read->run.length, .out = &out, .places_out = places,
                                    .lines_out = &line, .picks_out = read->picks, .owner = g_skeleton_owner);
        skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void r2d_skeleton_split_opened(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    s_split.open = split_offered(picks);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_split.picks, .src = picks, .bytes = sizeof(picks));
    if (s_split.open)
    {
        split_most_read();
    }
}

void r2d_skeleton_split_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_split.open = 0;
    s_split.held = 0;
}

void r2d_skeleton_split_turned(const R2dSkeletonEditorCfg *args)
{
    if (split_kept())
    {
        s_split.options ^= args->at & (REDDO2D_SPLIT_NESTED | REDDO2D_SPLIT_FIBONACCI);
        // the chain of a nested bone is longer, and thus fewer of them can fit
        split_most_read();
    }
}

int r2d_skeleton_split_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_split.held && split_kept();
}

void r2d_skeleton_split_slid(const R2dSkeletonEditorCfg *args)
{
    if (split_kept() && (s_split.most >= SPLIT_LEAST))
    {
        s_split.held = 1;
        // the share goes from 0 to 1, and the number is REDDO2D_SPLITS at most
        const float across = arith_clamp_f32(args->place, 0.0f, 1.0f) * (float)(s_split.most - SPLIT_LEAST);
        s_split.count = SPLIT_LEAST + (unsigned int)arith_round_f32(across);
    }
}

unsigned int r2d_skeleton_split_put(const R2dSkeletonEditorCfg *args)
{
    if (!split_kept())
    {
        return 0u;
    }
    BoneSplitRead read = {.use = split_made};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = split_text_read,
                     .context = &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    s_split.open = 0;
    if (line != 0u)
    {
        skeleton_editor_bone_row_picked(args->key, line);
        skeleton_editor_picks_put(read.picks, line);
    }
    return line;
}

void skeleton_editor_split_shown(R2dSkeletonSplitShown *shown_out)
{
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    const unsigned int count = split_count();
    const int slides = s_split.most > SPLIT_LEAST;
    *shown_out =
        (R2dSkeletonSplitShown){.offered = split_offered(picks) ? 1u : 0u,
                                .open = split_kept(),
                                .options = split_options(),
                                .count = count,
                                .share = (slides && (count >= SPLIT_LEAST))
                                             ? ((float)(count - SPLIT_LEAST) / (float)(s_split.most - SPLIT_LEAST))
                                             : 0.0f,
                                .held = s_split.held,
                                .text = skeleton_editor_split_text()};
}

const char *skeleton_editor_split_text(void)
{
    skeleton_editor_number_put((float)split_count(), 1.0, s_split_text);
    return s_split_text;
}

void skeleton_editor_split_typed(const char *text, unsigned long long length)
{
    // an empty field keeps the number
    if (split_kept() && (length != 0ULL))
    {
        const unsigned long long asked = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = text);
        const unsigned int most = (s_split.most > SPLIT_LEAST) ? s_split.most : SPLIT_LEAST;
        // the number is `most` at most, inside an unsigned int
        const unsigned int count = (asked < (unsigned long long)most) ? (unsigned int)asked : most;
        s_split.count = (count > SPLIT_LEAST) ? count : SPLIT_LEAST;
    }
}

void skeleton_editor_split_stepped(int up)
{
    if (split_kept())
    {
        const unsigned int count = split_count();
        const unsigned int less = (count > SPLIT_LEAST) ? (count - 1u) : SPLIT_LEAST;
        const unsigned int more = (count < s_split.most) ? (count + 1u) : count;
        s_split.count = up ? more : less;
    }
}

void skeleton_editor_split_released(void)
{
    s_split.held = 0;
}
