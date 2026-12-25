// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_take_test.c: the check of the take of the keys of an animation, with no editor. Each check fills the take
// from one text, edits its keys, and compares the body that a write makes
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_take.h"
#include "../cli/cli_check.h"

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
static R2dSkeletonTakeClip s_clip;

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
    use->filled = EMBED_CALL(r2d_skeleton_take.filled, R2dSkeletonTakeCfg, .take = &s_take, .skeleton = skeleton,
                             .animation = 0u, .text = s_text, .length = (unsigned int)(sizeof(s_text) - 1u),
                             .lines_read = use->lines, .lines_count = use->count, .owner = g_view_owner);
    if (use->separates)
    {
        const unsigned long long bones[REDDO2D_POSE_BONE_WORDS] = {1ULL};
        use->changed =
            EMBED_CALL(r2d_skeleton_take.separated, R2dSkeletonTakeCfg, .take = &s_take, .skeleton = skeleton,
                       .animation = 0u, .bones_read = bones, .tool = REDDO2D_TOOL_TRANSLATE, .slot = REDDO2D_NONE,
                       .separate = 1u, .owner = g_view_owner);
    }
}

// the take filled from the text, with the `count` keys at the sorted lines `lines` selected, 1 where the read filled it
static int filled(const unsigned int *lines, unsigned int count)
{
    TakeUse use = {lines, count, 0, 0, 0};
    return EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = sizeof(s_text) - 1u,
                      .use = take_used, .context = &use, .owner = g_view_owner) &&
           use.filled;
}

// 1 where a write of the take, with the selected keys `shift` seconds on, makes the body `body`
static int writes(double shift, const char *body)
{
    R2dSkeletonTakeBody made = {NULL, 0u, 0u};
    if (!EMBED_CALL(r2d_skeleton_take.written, R2dSkeletonTakeCfg, .take = &s_take, .write = REDDO2D_DOPESHEET_MOVED,
                    .shift = shift, .factor = 1.0, .body_out = &made, .owner = g_view_owner))
    {
        return 0;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = body, .cap = TEXT_BYTES);
    const int same = (made.bytes == length) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = made.cell,
                                                          .cap = made.bytes, .other = body, .other_len = length);
    g_platform_guard->buf_release(made.cell, g_view_owner);
    return same;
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
    (void)filled(NULL, 0u);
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

// Four bones, and attachments with 6 and 8 numbers. The lines 24 to 32 of this text have its keys
static const char s_pairs[] = "skeleton o\nfps 10\nbone root\nbone root.a x 4\nbone root.b x 4\nbone root.c x 4\n"
                              "bone root.d x 4\nslot root.band attachment band\nslot root.belt attachment belt\n"
                              "skin default\nattachment root.band.band boundingbox\nvertices 0 0 4 0 0 4\nend\n"
                              "attachment root.belt.belt boundingbox\nvertices 0 0 4 0 0 4\nend\n"
                              "attachment root.belt.strap boundingbox\nvertices 0 0 4 0 4 4 0 4\nend\n"
                              "attachment root.belt.flat region width 4 height 4\nend\nanimation walk\ntime 0\n"
                              "root.a.rotate(deg 1)\nroot.b.rotate(deg 2)\nroot.belt.deform(strap offset 2)\n"
                              "vertices 1 1 1 1 1 1\nroot.belt.deform(belt offset 2)\nvertices 5 5\ntime 1\n"
                              "root.c.translate(px 1 2)\nroot.d.translatex(px 3)\nend\n";
// the bytes of a write of this text at most
#define PAIRS_BYTES 2048u

// A copy of keys of the pairs and its paste. It has the sorted lines of the keys with their count. Then come the names
// of the nodes that take the keys, and the time. `made` is the count of the new keys
typedef struct
{
    unsigned int lines[2];
    unsigned int count;
    const char *onto[2];
    double seconds;
    unsigned int made;
} PairsUse;

static void pairs_used(const Reddo2dSkeleton *skeleton, void *context)
{
    PairsUse *const use = (PairsUse *)context;
    unsigned int nodes[2];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < 2u) && (use->onto[at] != NULL); at += 1u)
    {
        unsigned int node =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = use->onto[at]);
        for (unsigned int each = 0u; each < skeleton->count.attachments; each += 1u)
        {
            node = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->attachments[each].name,
                              .other = use->onto[at], .cap = REDDO2D_CHAIN_BYTES)
                       ? REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, each)
                       : node;
        }
        nodes[count] = node;
        count += 1u;
    }
    const int copied = EMBED_CALL(r2d_skeleton_take.filled, R2dSkeletonTakeCfg, .take = &s_take, .skeleton = skeleton,
                                  .animation = 0u, .text = s_pairs, .length = (unsigned int)(sizeof(s_pairs) - 1u),
                                  .lines_read = use->lines, .lines_count = use->count, .owner = g_view_owner) &&
                       EMBED_CALL(r2d_skeleton_take.copied, R2dSkeletonTakeCfg, .take_read = &s_take, .clip = &s_clip);
    use->made = copied ? EMBED_CALL(r2d_skeleton_take.pasted, R2dSkeletonTakeCfg, .take = &s_take, .clip_read = &s_clip,
                                    .skeleton = skeleton, .seconds = use->seconds, .nodes_read = nodes,
                                    .nodes_count = count, .owner = g_view_owner)
                       : REDDO2D_NONE;
}

// 1 where the paste of `use` makes `made` new keys, and its write has `body`
static int pairs(PairsUse use, unsigned int made, const char *body)
{
    R2dSkeletonTakeBody wrote = {NULL, 0u, 0u};
    if (!EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_pairs, .length = sizeof(s_pairs) - 1u,
                    .use = pairs_used, .context = &use, .owner = g_view_owner) ||
        (use.made != made) ||
        !EMBED_CALL(r2d_skeleton_take.written, R2dSkeletonTakeCfg, .take = &s_take, .write = REDDO2D_DOPESHEET_MOVED,
                    .factor = 1.0, .body_out = &wrote, .owner = g_view_owner))
    {
        return 0;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = body, .cap = PAIRS_BYTES);
    const int held = EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = wrote.cell, .cap = wrote.bytes, .other = body,
                                .other_cap = length + 1u, .other_len = length);
    g_platform_guard->buf_release(wrote.cell, g_view_owner);
    return held;
}

// The bones, slots and attachments that a paste of keys goes onto
static void pairs_checked(void)
{
    static const char s_strap[] = "root.belt.deform(strap offset 2)\nvertices 1 1 1 1 1 1\n"
                                  "root.belt.deform(belt offset 2)\nvertices 5 5\n";
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .onto = {"root.c", "root.d"}, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.c.rotate(deg 1)\nroot.d.rotate(deg 2)\ntime 1\n"),
              "keys of two bones go onto two other bones in their order");
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .onto = {"root.b"}, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.a.rotate(deg 1)\nroot.b.rotate(deg 2)\ntime 1\n"),
              "keys of two bones stay on their bones where the selected bone is one of them");
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.a.rotate(deg 1)\nroot.b.rotate(deg 2)\ntime 1\n"),
              "keys stay on their bones with no bone selected");
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .onto = {"root.c"}, .seconds = 0.5}, 1u,
                    "time 0.5\nroot.c.rotate(deg 1)\ntime 1\n"),
              "one other bone takes the keys of the first bone");
    cli_check(pairs((PairsUse){.lines = {24u}, .count = 1u, .onto = {"root.c", "root.d"}, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.c.rotate(deg 1)\nroot.d.rotate(deg 1)\ntime 1\n"),
              "a key of one bone goes onto each selected bone");
    cli_check(pairs((PairsUse){.lines = {28u}, .count = 1u, .onto = {"band"}, .seconds = 0.5}, 1u,
                    "time 0.5\nroot.band.deform(band offset 2)\nvertices 5 5\ntime 1\n"),
              "a deform key goes onto the attachment of another `slot`");
    cli_check(pairs((PairsUse){.lines = {28u}, .count = 1u, .onto = {"strap"}, .seconds = 0.0}, 1u,
                    "root.belt.deform(belt offset 2)\nvertices 5 5\nroot.belt.deform(strap offset 2)\nvertices 5 5\n"),
              "a deform key takes the place of the key of its new attachment, and the one that it came from stays");
    cli_check(pairs((PairsUse){.lines = {28u}, .count = 1u, .seconds = 0.0}, 1u, s_strap),
              "a deform key takes no key of another attachment of its `slot` away");
    cli_check(pairs((PairsUse){.lines = {26u}, .count = 1u, .onto = {"band"}, .seconds = 0.5}, 0u, s_strap) &&
                  pairs((PairsUse){.lines = {28u}, .count = 1u, .onto = {"flat"}, .seconds = 0.5}, 0u, s_strap),
              "an attachment with too few vertices takes no deform key");
    cli_check(pairs((PairsUse){.lines = {31u}, .count = 1u, .onto = {"root.d"}, .seconds = 0.5}, 0u, s_strap) &&
                  pairs((PairsUse){.lines = {31u}, .count = 1u, .onto = {"root.a"}, .seconds = 0.5}, 1u,
                        "time 0.5\nroot.a.translate(px 1 2)\n"),
              "a bone with X and Y apart takes no key that has them as one");
}

// the root arm of the text of this check, for the paste of its clipboard at 1 second
static void clip_put(const Reddo2dSkeleton *skeleton, void *context)
{
    const unsigned int node =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = "root.arm");
    *(unsigned int *)context =
        EMBED_CALL(r2d_skeleton_take.pasted, R2dSkeletonTakeCfg, .take = &s_take, .clip_read = &s_clip,
                   .skeleton = skeleton, .seconds = 1.0, .nodes_read = &node, .nodes_count = 1u, .owner = g_view_owner);
}

static void clip_checked(void)
{
    const unsigned int lines[1] = {8u};
    (void)filled(NULL, 0u);
    s_clip.count = 7u;
    cli_check(!EMBED_CALL(r2d_skeleton_take.copied, R2dSkeletonTakeCfg, .take_read = &s_take, .clip = &s_clip) &&
                  (s_clip.count == 7u),
              "a copy of no key leaves the clipboard");
    (void)filled(lines, 1u);
    cli_check(EMBED_CALL(r2d_skeleton_take.copied, R2dSkeletonTakeCfg, .take_read = &s_take, .clip = &s_clip) &&
                  (s_clip.count == 1u) && (s_clip.first == 0.0),
              "a copy keeps the selected key");
    unsigned int made = 0u;
    cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = sizeof(s_text) - 1u,
                         .use = clip_put, .context = &made, .owner = g_view_owner) &&
                  (made == 1u) &&
                  writes(0.0, "time 0\nroot.rotate(deg 1)\ntime 0.5\nroot.rotate(deg 2)\nroot.arm.rotate(deg 3)\n"
                              "time 1\nroot.rotate(deg 4)\nroot.arm.rotate(deg 1)\n"),
              "a paste puts the key onto the selected bone at the frame on show");
    cli_check((s_take.entries[0].selected == 0u) && (s_take.entries[s_take.count - 1u].selected == 1u),
              "a pasted key alone stands selected");
}

static void curve_checked(void)
{
    const unsigned int lines[1] = {10u};
    (void)filled(NULL, 0u);
    cli_check(
        !EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = &s_take, .curve = REDDO2D_CURVE_STEPPED),
        "a curve with no selected key changes nothing");
    (void)filled(lines, 1u);
    cli_check(
        EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg, .take = &s_take, .curve = REDDO2D_CURVE_STEPPED) &&
            (s_take.entries[1].own == REDDO2D_CURVE_STEPPED) && (s_take.entries[0].own != REDDO2D_CURVE_STEPPED),
        "a curve goes onto the selected key alone");
    TakeUse use = {lines, 1u, 0, 1, 0};
    cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = sizeof(s_text) - 1u,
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
    clip_checked();
    pairs_checked();
    curve_checked();
    return cli_on_check();
}
