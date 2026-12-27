// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_type_test.c: the check of the type of a key, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_key_type.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// a constraint of two kinds, the first an ik and the second a transform constraint
static const char s_text[] =
    "skeleton t\nfps 10\nbone root\nbone root.arm\nbone root.leg\n"
    "ik reach bones root.leg target root.arm\ntransform follow bones root.arm target root.leg\n";

static unsigned int typed(const Reddo2dSkeleton *skeleton, unsigned int timeline, unsigned int target)
{
    return EMBED_CALL(r2d_skeleton_key_type.of, R2dSkeletonKeyTypeCfg, .skeleton_read = skeleton, .timeline = timeline,
                      .target = target);
}

static void types_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    const unsigned int bone = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u);
    cli_check((typed(skeleton, REDDO2D_TIMELINE_ROTATE, bone) == R2D_SKELETON_KEY_ROTATE) &&
                  (typed(skeleton, REDDO2D_TIMELINE_TRANSLATE_X, bone) == R2D_SKELETON_KEY_TRANSLATE) &&
                  (typed(skeleton, REDDO2D_TIMELINE_SCALE_Y, bone) == R2D_SKELETON_KEY_SCALE),
              "the X and the Y of a bone transform have the type of both");
    cli_check((typed(skeleton, REDDO2D_TIMELINE_MIX, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, 0u)) ==
               R2D_SKELETON_KEY_IK) &&
                  (typed(skeleton, REDDO2D_TIMELINE_MIX, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, 1u)) ==
                   R2D_SKELETON_KEY_TRANSFORM),
              "a mix key has the type of its constraint");
    cli_check(typed(skeleton, REDDO2D_NONE, bone) == R2D_SKELETON_KEY_MIXED, "a key with no timeline has no one type");
    cli_check(
        (EMBED_CALL(r2d_skeleton_key_type.row, R2dSkeletonKeyTypeCfg, .skeleton_read = skeleton,
                    .kind = REDDO2D_DOPESHEET_RECORD, .timeline = REDDO2D_NONE,
                    .target = bone) == R2D_SKELETON_KEY_MIXED) &&
            (EMBED_CALL(r2d_skeleton_key_type.row, R2dSkeletonKeyTypeCfg, .skeleton_read = skeleton,
                        .kind = REDDO2D_DOPESHEET_RECORD, .timeline = REDDO2D_NONE,
                        .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, 0u)) == R2D_SKELETON_KEY_EVENT) &&
            (EMBED_CALL(r2d_skeleton_key_type.row, R2dSkeletonKeyTypeCfg, .skeleton_read = skeleton,
                        .kind = REDDO2D_DOPESHEET_TIMELINE, .timeline = REDDO2D_TIMELINE_SHEAR,
                        .target = bone) == R2D_SKELETON_KEY_SHEAR),
        "the row of a timeline and the row of an event have one type, and the row of a bone has none");
}

// The overview holds the five keys, not in the order of their frames. The bone holds the keys that its two rows have at
// the frame 0
static void mixed_checked(void)
{
    static const R2dSkeletonSheetRow s_rows[4] = {{.kind = REDDO2D_DOPESHEET_OVERVIEW, .first = 0u, .keys = 5u},
                                                  {.kind = REDDO2D_DOPESHEET_RECORD, .first = 5u, .keys = 2u},
                                                  {.kind = REDDO2D_DOPESHEET_TIMELINE, .first = 7u, .keys = 3u},
                                                  {.kind = REDDO2D_DOPESHEET_TIMELINE, .first = 10u, .keys = 2u}};
    const unsigned int turn = R2D_SKELETON_KEY_ROTATE;
    const unsigned int move = R2D_SKELETON_KEY_TRANSLATE;
    const unsigned int frames[12] = {0u, 4u, 9u, 0u, 9u, 0u, 0u, 0u, 4u, 9u, 0u, 9u};
    const unsigned int types[12] = {turn, turn, turn, move, move, turn, move, turn, turn, turn, move, move};
    const unsigned int both = R2D_SKELETON_KEY_MIXED;
    const unsigned int wanted[12] = {both, turn, turn, both, move, both, both, turn, turn, turn, move, move};
    R2dSkeletonSheetKey keys[12] = {{0}};
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        keys[at].frame = frames[at];
        keys[at].type = types[at];
    }
    // the last key stands between two frames, and thus alone
    keys[4].part = 1u;
    keys[11].part = 1u;
    EMBED_CALL(r2d_skeleton_key_type.mixed, R2dSkeletonKeyTypeCfg, .rows_read = s_rows, .rows = 4u, .keys_out = keys,
               .keys = 12u, .owner = g_view_owner);
    int same = 1;
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        same = same && (keys[at].type == wanted[at]);
    }
    cli_check(same,
              "keys of two types at one place of the overview or of a bone are mixed, and a timeline keeps its own");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = types_used, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text of the check reads");
    mixed_checked();
    return cli_on_check();
}
