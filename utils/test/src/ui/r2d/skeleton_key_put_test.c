// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_put_test.c: the check of the puts of keys, with no editor. Each check gives one change to a put, and it
// looks for the statement of the key in the body that a write makes. It also checks the table of the deforms
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_deform.h"
#include "../../../../../ui/r2d/skeleton/skeleton_key_put.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the bytes of a statement of this check at most
#define SAID_BYTES 128u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] =
    "skeleton o\nfps 10\nbone root\nbone root.arm x 4\nslot root.hand color ff0000ff attachment box\nslot root.foot\n"
    "ik root.reach bones root.arm target root mix 0.5\nevent step int 3\nskin default\n"
    "attachment root.hand.box boundingbox\nvertices 0 0 4 0 4 4\nend\n"
    "attachment root.foot.shoe boundingbox\nvertices 0 0 2 0 2 2 0 2\nend\nend\n"
    "animation walk\ntime 0\nroot.rotate(deg 1)\nend\n";

static R2dSkeletonTake s_take;
static Reddo2dPose s_pose;

// 1 where a write of the take has the statement `said`
static int writes(const char *said)
{
    R2dSkeletonTakeBody made = {NULL, 0u, 0u};
    if (!EMBED_CALL(r2d_skeleton_take.written, R2dSkeletonTakeCfg, .take = &s_take, .write = REDDO2D_DOPESHEET_MOVED,
                    .factor = 1.0, .body_out = &made, .owner = g_view_owner))
    {
        return 0;
    }
    const int has =
        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = made.cell, .cap = made.bytes, .other = said,
                   .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = said, .cap = SAID_BYTES)) != 0;
    g_platform_guard->buf_release(made.cell, g_view_owner);
    return has;
}

// the take filled from the text again, with no key of a put
static void take_begun(const Reddo2dSkeleton *skeleton)
{
    (void)EMBED_CALL(r2d_skeleton_take.filled, R2dSkeletonTakeCfg, .take = &s_take, .skeleton = skeleton,
                     .text = s_text, .length = (unsigned int)(sizeof(s_text) - 1u), .owner = g_view_owner);
}

static void puts_checked(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    unsigned int any = 0u;
    unsigned int timelines[REDDO2D_BONES] = {0u};
    R2dSkeletonKeyPutCfg put = {
        .take = &s_take, .skeleton = skeleton, .frame = 5u, .pose = &s_pose, .any = &any, .timelines = timelines};
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);

    take_begun(skeleton);
    cli_check(r2d_skeleton_key_put.bones(&put) && (any == 0u), "a put with no change says that it put no key");
    timelines[1] = 1u << REDDO2D_TIMELINE_ROTATE;
    s_pose.bones[1].local.rotation = 30.0;
    cli_check(r2d_skeleton_key_put.bones(&put) && (any == 1u) && writes("time 0.5\nroot.arm.rotate(deg 30)\n"),
              "a bone takes a key at the frame on show");

    take_begun(skeleton);
    const unsigned long long second[R2D_SKELETON_DEFORM_WORDS] = {2ULL};
    const unsigned int places[REDDO2D_BONES] = {REDDO2D_NONE, REDDO2D_NONE};
    put.bits_read = second;
    put.places_read = places;
    cli_check(r2d_skeleton_key_put.attachments(&put) && writes("time 0.5\nroot.foot.attachment()\n"),
              "a slot takes a key of its attachment");

    take_begun(skeleton);
    unsigned int keying[REDDO2D_SLOTS] = {[1] = 1u << R2D_SKELETON_SLOT_ALPHA};
    unsigned int faded[REDDO2D_SLOTS] = {0u};
    put.keying = keying;
    put.faded = faded;
    cli_check(r2d_skeleton_key_put.colors(&put) && writes("root.foot.rgba(ffffffff)\n"),
              "a color with its parts together takes one key of both");
    take_begun(skeleton);
    faded[1] = 1u;
    cli_check(r2d_skeleton_key_put.colors(&put) && writes("root.foot.alpha(") && !writes("root.foot.rgb"),
              "a color with its parts apart takes the key of the part alone");

    take_begun(skeleton);
    any = 0u;
    put.places_read = NULL;
    cli_check(r2d_skeleton_key_put.order(&put) && (any == 0u), "no change of the draw order puts no key");

    take_begun(skeleton);
    R2dSkeletonEventChange events[2] = {{.event = 0u, .keying = 0u}, {.event = 0u, .keying = 1u}};
    events[1].values.amounts[0] = 7.0;
    put.events = events;
    put.count = 1u;
    cli_check(r2d_skeleton_key_put.events(&put) && !writes("event step"), "an event that waits for no key takes none");
    put.count = 2u;
    cli_check(r2d_skeleton_key_put.events(&put) && writes("event step int 7"), "an event takes its key");

    take_begun(skeleton);
    static float s_values[REDDO2D_CONSTRAINTS][REDDO2D_CONSTRAINT_VALUES];
    unsigned int constraint[REDDO2D_CONSTRAINTS] = {1u};
    put.keying = constraint;
    put.values_read = (const float (*)[REDDO2D_CONSTRAINT_VALUES])s_values;
    cli_check(r2d_skeleton_key_put.constraints(&put) && writes("root.reach.mix("), "a constraint takes its key");

    take_begun(skeleton);
    const float deforms[14] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 9.0f, 0.0f, 2.0f, 2.0f, 0.0f, 2.0f};
    put.deforms = deforms;
    cli_check(r2d_skeleton_key_put.deforms(&put) && writes("root.foot.deform(shoe offset 2)\nvertices 7\n"),
              "an attachment takes the key of its deform");
}

static void timelines_checked(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    const unsigned int across = REDDO2D_EDIT_BIT(REDDO2D_BONE_X);
    cli_check(EMBED_CALL(r2d_skeleton_key_put.timelines, R2dSkeletonKeyPutCfg, .changed = across) ==
                  (1u << REDDO2D_TIMELINE_TRANSLATE),
              "a change of X keys X and Y as one");
    cli_check(EMBED_CALL(r2d_skeleton_key_put.timelines, R2dSkeletonKeyPutCfg, .changed = across,
                         .apart = 1u << REDDO2D_TOOL_TRANSLATE) == (1u << REDDO2D_TIMELINE_TRANSLATE_X),
              "with Separate, a change of X keys X alone");
    cli_check(EMBED_CALL(r2d_skeleton_key_put.values, R2dSkeletonKeyPutCfg,
                         .changed = 1u << REDDO2D_TIMELINE_TRANSLATE) == (across | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y)),
              "a key of a translate holds X and Y");
    unsigned int timelines[REDDO2D_BONES] = {0u};
    const unsigned int line = skeleton->keys[skeleton->animations[0].first_key].line;
    EMBED_CALL(r2d_skeleton_key_put.lines, R2dSkeletonKeyPutCfg, .skeleton = skeleton, .timelines = timelines,
               .places_read = &line, .count = 1u);
    cli_check(timelines[0] == (1u << REDDO2D_TIMELINE_ROTATE), "a line of a key gives the timeline of its bone");
    cli_check(EMBED_CALL(r2d_skeleton_key_put.color_timeline, R2dSkeletonKeyPutCfg, .skeleton = skeleton, .at = 0u,
                         .changed = R2D_SKELETON_SLOT_COLOR, .apart = 1u) == REDDO2D_TIMELINE_RGB,
              "a color with no dark color has the plain timeline");
}

static void deforms_checked(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    cli_check((EMBED_CALL(r2d_skeleton_deform.numbers, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = 0u) == 6u) &&
                  (EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = 1u) == 6u) &&
                  (EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = 2u) == 14u),
              "the numbers of each attachment come after those of the one before it");
    cli_check(EMBED_CALL(r2d_skeleton_deform.keyer, R2dSkeletonDeformCfg, .skeleton = skeleton, .at = 1u) == 1u,
              "a key of a plain attachment names the attachment");
    const float numbers[14] = {0.0f};
    const unsigned long long first[R2D_SKELETON_DEFORM_WORDS] = {1ULL};
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);
    EMBED_CALL(r2d_skeleton_deform.given, R2dSkeletonDeformCfg, .pose = &s_pose, .bits_read = first, .numbers = numbers,
               .room = 5u);
    cli_check(s_pose.slots[0].numbers != numbers, "a table with no room for the attachment gives no numbers");
    EMBED_CALL(r2d_skeleton_deform.given, R2dSkeletonDeformCfg, .pose = &s_pose, .bits_read = first, .numbers = numbers,
               .room = 14u);
    cli_check(s_pose.slots[0].numbers == numbers, "the slot of a changed attachment takes its numbers");
}

static void tools_checked(void)
{
    const unsigned int changed = REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X);
    cli_check((EMBED_CALL(r2d_skeleton_key_put.tools, R2dSkeletonKeyPutCfg, .changed = changed) ==
               ((1u << REDDO2D_TOOL_TRANSLATE) | (1u << REDDO2D_TOOL_SHEAR))) &&
                  (EMBED_CALL(r2d_skeleton_key_put.tools, R2dSkeletonKeyPutCfg, .changed = 0u) == 0u),
              "a value of a bone gives its tool");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    tools_checked();
    void (*const checks[3])(const Reddo2dSkeleton *skeleton, void *context) = {puts_checked, timelines_checked,
                                                                               deforms_checked};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = sizeof(s_text) - 1u,
                             .use = checks[at], .owner = g_view_owner),
                  "the text of the check reads as a skeleton");
    }
    return cli_on_check();
}
