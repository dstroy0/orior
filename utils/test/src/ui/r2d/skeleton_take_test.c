// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_take_test.c: the check of the take of the keys of an animation, with no editor. Each check fills the take
// from one text, edits its keys, and compares the body that a write makes
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_take.h"
#include "../cli/cli_check.h"
#include "skeleton_take_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the bytes of a text of this check at most
#define TEXT_BYTES 1024u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the lines 8, 10, 11 and 13 of this text are its keys
static const char s_text[] =
    "skeleton o\nfps 10\nbone root\nbone root.arm x 4\nslot root.hand\nanimation walk\ntime 0\n"
    "root.rotate(deg 1)\ntime 0.5\nroot.rotate(deg 2)\nroot.arm.rotate(deg 3)\ntime 1\n"
    "root.rotate(deg 4)\nend\n";

static R2dSkeletonTake s_take;
static R2dSkeletonTakeKept s_kept;

// A use of the take: the sorted lines of the selected keys with their count, and whether the read filled the take. With
// a tool, the use also puts the keys of the tool on the root apart, and `changed` is its answer
typedef struct
{
    const unsigned int *lines;
    unsigned int count;
    int filled;
    int separates;
    int changed;
} TakeUse;

static void take_used(const Reddo2dSkeleton *skeleton, void *context)
{
    TakeUse *const use = (TakeUse *)context;
    use->filled =
        take_filled(&s_take, skeleton, s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u), use->lines, use->count);
    if (use->separates)
    {
        const unsigned long long bones[REDDO2D_POSE_BONE_WORDS] = {1ULL};
        use->changed = EMBED_CALL(r2d_skeleton_take.separated, R2dSkeletonTakeCfg, .take = &s_take,
                                  .skeleton = skeleton, .animation = 0u, .bones_read = bones,
                                  .tool = REDDO2D_TOOL_TRANSLATE, .separate = 1u, .owner = g_view_owner);
    }
}

// the take filled from the text, with the `count` keys at the sorted lines `lines` selected, 1 where the read filled it
static int filled(const unsigned int *lines, unsigned int count)
{
    TakeUse use = {lines, count, 0, 0, 0};
    return EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                      .use = take_used, .context = &use, .owner = g_view_owner) &&
           use.filled;
}

// 1 where a write of the take, with the selected keys `shift` seconds on, makes the body `body`
static int writes(double shift, const char *body)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = body, .cap = TEXT_BYTES);
    return take_written(&s_take, shift) && (s_take_length == length) &&
           EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_take_written, .cap = s_take_length, .other = body,
                      .other_len = length);
}

// the place in the take of the key at the line `line`
static unsigned int found(unsigned int line)
{
    return EMBED_CALL(r2d_skeleton_take.found, R2dSkeletonTakeCfg, .take_read = &s_take, .line = line);
}

static void fill_checked(void)
{
    const unsigned int lines[1] = {10u};
    cli_check(filled(lines, 1u) && (s_take.count == 4u) && (s_take.fps == 10.0) && (s_take.least == 0.5),
              "a take has each key of the body, and the time of the selected one");
    cli_check((found(8u) == 0u) && (found(11u) == 2u) && (found(9u) == REDDO2D_NONE),
              "a line of a key gives its place, and another line gives none");
    cli_check(writes(0.2, "time 0\nroot.rotate(deg 1)\ntime 0.5\nroot.arm.rotate(deg 3)\ntime 0.7\nroot.rotate(deg 2)\n"
                          "time 1\nroot.rotate(deg 4)\n"),
              "a write moves the selected key alone");
    unsigned int after[R2D_SKELETON_TAKE_KEYS];
    cli_check(
        (EMBED_CALL(r2d_skeleton_take.lines, R2dSkeletonTakeCfg, .take_read = &s_take, .lines_out = after) == 1u) &&
            (after[0] == 12u),
        "the selected key has its new line after the write");
}

static void carry_checked(void)
{
    const unsigned int lines[1] = {10u};
    (void)filled(lines, 1u);
    EMBED_CALL(r2d_skeleton_take.marked, R2dSkeletonTakeCfg, .take = &s_take, .owner = g_view_owner);
    cli_check((s_take.carried[0] == 0u) && (s_take.carried[1] == 0u) && (s_take.carried[2] == 0u) &&
                  (s_take.carried[3] == 1u),
              "Shift marks the keys after the selected key on its timeline alone");
    EMBED_CALL(r2d_skeleton_take.carried, R2dSkeletonTakeCfg, .take = &s_take, .carries = 1);
    cli_check((s_take.entries[3].selected == 1u) && (s_take.entries[2].selected == 0u),
              "a marked key moves with Shift");
    unsigned int after[R2D_SKELETON_TAKE_KEYS];
    cli_check(
        writes(0.5, "time 0\nroot.rotate(deg 1)\ntime 0.5\nroot.arm.rotate(deg 3)\ntime 1\nroot.rotate(deg 2)\n"
                    "time 1.5\nroot.rotate(deg 4)\n") &&
            (EMBED_CALL(r2d_skeleton_take.lines, R2dSkeletonTakeCfg, .take_read = &s_take, .lines_out = after) == 1u),
        "the key that Shift carries stays out of the selection");
    EMBED_CALL(r2d_skeleton_take.carried, R2dSkeletonTakeCfg, .take = &s_take, .carries = 0);
    cli_check(s_take.entries[3].selected == 0u, "a marked key stays with no Shift");
    (void)filled(EMBED_NULL, 0u);
    EMBED_CALL(r2d_skeleton_take.marked, R2dSkeletonTakeCfg, .take = &s_take, .owner = g_view_owner);
    cli_check(s_take.carried[3] == 0u, "a take with no selected key marks none");
}

static void twin_checked(void)
{
    const unsigned int lines[1] = {10u};
    unsigned int twins[R2D_SKELETON_TAKE_KEYS];
    (void)filled(lines, 1u);
    cli_check(EMBED_CALL(r2d_skeleton_take.twinned, R2dSkeletonTakeCfg, .take = &s_take, .lines_out = twins) &&
                  (s_take.count == 5u) && (twins[0] == 0u) && (twins[1] == 4u) && (s_take.entries[1].selected == 0u) &&
                  (s_take.entries[4].selected == 1u) && (found(10u) == 1u),
              "a selected key gives its selection to a twin, and its line still finds the key itself");
    cli_check(writes(0.2, "time 0\nroot.rotate(deg 1)\ntime 0.5\nroot.rotate(deg 2)\nroot.arm.rotate(deg 3)\n"
                          "time 0.7\nroot.rotate(deg 2)\ntime 1\nroot.rotate(deg 4)\n"),
              "a move of the twin copies the key");
}

static void drag_checked(void)
{
    const unsigned int lines[1] = {10u};
    (void)filled(lines, 1u);
    cli_check(EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = &s_take, .frames = 2.4) == 0.2,
              "a drag goes by whole frames");
    cli_check(EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = &s_take, .frames = 2.5, .free = 1) ==
                  0.25,
              "a free drag goes between frames");
    cli_check(EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = &s_take, .frames = -9.0) == -0.5,
              "a drag stops the first selected key at 0");
    cli_check(EMBED_CALL(r2d_skeleton_take.shift, R2dSkeletonTakeCfg, .take_read = &s_take, .frames = -9.0,
                         .wraps = 1) == -0.9,
              "Offset goes before 0");
    cli_check(EMBED_CALL(r2d_skeleton_take.factor, R2dSkeletonTakeCfg, .frames = 9.6, .moving = 10.0, .pivot = 0.0) ==
                  2.0,
              "an edge of a box gives the factor from the other edge");
}

static void offset_checked(void)
{
    const unsigned int lines[1] = {10u};
    (void)filled(lines, 1u);
    EMBED_CALL(r2d_skeleton_take.kept, R2dSkeletonTakeCfg, .take_read = &s_take, .kept = &s_kept);
    cli_check(EMBED_CALL(r2d_skeleton_take.offset, R2dSkeletonTakeCfg, .take = &s_take, .shift = 0.2,
                         .owner = g_view_owner) &&
                  (s_take.wrapped == 1) && (s_take.entries[found(10u)].time > 0.6),
              "Offset moves the selected key inside the loop");
    EMBED_CALL(r2d_skeleton_take.restored, R2dSkeletonTakeCfg, .take = &s_take, .kept_read = &s_kept);
    cli_check((s_take.wrapped == 0) && (s_take.entries[1].time == 0.5) && (s_take.count == s_kept.count),
              "the kept keys give the take back");
}

static void curve_checked(void)
{
    const unsigned int lines[1] = {10u};
    (void)filled(EMBED_NULL, 0u);
    cli_check(
        !EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = &s_take, .curve = REDDO2D_CURVE_STEPPED),
        "a curve with no selected key changes nothing");
    (void)filled(lines, 1u);
    cli_check(
        EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = &s_take, .curve = REDDO2D_CURVE_STEPPED) &&
            (s_take.entries[1].own == REDDO2D_CURVE_STEPPED) && (s_take.entries[0].own != REDDO2D_CURVE_STEPPED),
        "a curve goes onto the selected key alone");
    const unsigned int last[1] = {13u};
    (void)filled(last, 1u);
    cli_check(
        EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = &s_take, .curve = REDDO2D_CURVE_STEPPED) &&
            (s_take.entries[1].own == REDDO2D_CURVE_STEPPED) && (s_take.entries[3].own != REDDO2D_CURVE_STEPPED),
        "with the last key as the selection, the key before it takes the curve");
    const unsigned int both[2] = {8u, 13u};
    (void)filled(both, 2u);
    cli_check(
        EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = &s_take, .curve = REDDO2D_CURVE_STEPPED) &&
            (s_take.entries[0].own == REDDO2D_CURVE_STEPPED) && (s_take.entries[1].own != REDDO2D_CURVE_STEPPED) &&
            (s_take.entries[3].own == REDDO2D_CURVE_STEPPED),
        "with more than one selected key, each of them takes the curve itself");
    TakeUse use = {lines, 1u, 0, 1, 0};
    cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                         .use = take_used, .context = &use, .owner = g_view_owner) &&
                  use.filled && !use.changed,
              "Separate changes no key of a bone with no key of the tool");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    fill_checked();
    carry_checked();
    twin_checked();
    drag_checked();
    offset_checked();
    curve_checked();
    return cli_on_check();
}
