// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_path_test.c: the check of the path attachment and the path constraint. A path reads its knots, its handles and
// its lengths. A path constraint puts two bones along a straight path down, each at its length from the one before, and
// turns each to the tangent. A path of constant speed and a path of the lengths of the file give the same places.
//
// A position in percent moves the bones half way along. Mixes of 0 leave the bones. A path with too few vertices, or
// with no lengths and no constant speed, refuses the read
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"
#include "verba_scribo/verba_linea.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static char s_text[2048];

// the bones and the `slot` of each check, then the straight path down from 0 to 30 in one curve
#define CHECK_HEAD                                                                                                     \
    "skeleton rope\nbone root\nbone root.a length 10\nbone root.a.b x 10 length 10\n"                                  \
    "slot root.line attachment line\nskin default\n"
#define CHECK_VERTICES "vertices 0 -10 0 0 0 10\nvertices 0 20 0 30 0 40\n"

// The text of the check: the head, the path with its keys and the lines of its body, and the constraint with its keys
static const char *text_of(const char *keys, const char *body, const char *constraint)
{
    VerbaLinea line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
    mmgr_line_put(&line, CHECK_HEAD "attachment root.line.line path");
    mmgr_line_put(&line, keys);
    mmgr_line_put(&line, "\n");
    mmgr_line_put(&line, body);
    mmgr_line_put(&line, "end\nend\npath root.follow bones root.a root.a.b target root.line");
    mmgr_line_put(&line, constraint);
    mmgr_line_put(&line, "\n");
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(s_text));
}

// The text read into the skeleton of the check, then its setup pose put in the world. The answer is the answer of the
// read
static unsigned int posed(const char *text)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text,
                                            .length = length_of(text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    const unsigned int answer =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length_of(text),
                   .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    }
    return answer;
}

// whether two numbers are within a thousandth of each other
static int near(float one, float other)
{
    return ((one - other) < 1e-3f) && ((other - one) < 1e-3f);
}

// Whether the bone `name` is at `x`, `y` in the world, with its x axis turned by the cosine `cos` and the sine `sin`
static int bone_is(const char *name, float x, float y, float cos, float sin)
{
    const unsigned int place =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
    const Reddo2dPoseBone *const bone = &s_pose.bones[REDDO2D_SKELETON_INDEX(place)];
    return near(bone->world_x, x) && near(bone->world_y, y) && near(bone->a, cos) && near(bone->c, sin);
}

static void paths_checked(void)
{
    cli_check(posed(text_of("", CHECK_VERTICES, "")) == REDDO2D_READ, "a skeleton with a path reads");
    const Reddo2dAttachment *const path = &s_skeleton.attachments[0];
    cli_check((path->type == REDDO2D_ATTACHMENT_PATH) && (path->vertices == 6u) &&
                  (path->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] == 1.0) &&
                  (path->value[REDDO2D_ATTACHMENT_CLOSED] == 0.0),
              "a path reads its vertices, and its speed is constant where it gives none");
    cli_check(bone_is("root.a", 0.0f, 0.0f, 0.0f, 1.0f) && bone_is("root.a.b", 0.0f, 10.0f, 0.0f, 1.0f),
              "a path of constant speed puts each bone at its length along it, turned to the tangent");
    cli_check(posed(text_of(" constantSpeed false", CHECK_VERTICES "lengths 30 30\n", "")) == REDDO2D_READ,
              "a path with the lengths of the file reads");
    cli_check(bone_is("root.a", 0.0f, 0.0f, 0.0f, 1.0f) && bone_is("root.a.b", 0.0f, 10.0f, 0.0f, 1.0f),
              "a path of the lengths of the file gives the same places");
    cli_check((posed(text_of("", CHECK_VERTICES, " position 0.5")) == REDDO2D_READ) &&
                  bone_is("root.a", 0.0f, 15.0f, 0.0f, 1.0f) && bone_is("root.a.b", 0.0f, 25.0f, 0.0f, 1.0f),
              "a position of a half in percent puts the bones half way along");
    cli_check((posed(text_of("", CHECK_VERTICES, " mixRotate 0 mixX 0 mixY 0")) == REDDO2D_READ) &&
                  bone_is("root.a", 0.0f, 0.0f, 1.0f, 0.0f) && bone_is("root.a.b", 10.0f, 0.0f, 1.0f, 0.0f),
              "mixes of 0 leave the bones where the setup puts them");
}

static void refusals_checked(void)
{
    cli_check(posed(text_of("", "vertices 0 0 0 10 0 20\n", "")) == REDDO2D_WORD_COUNT,
              "a path of one knot is a refusal");
    cli_check(posed(text_of(" constantSpeed false", CHECK_VERTICES, "")) == REDDO2D_WORD_COUNT,
              "a path with no lengths and no constant speed is a refusal");
}

// The position handle of the constraint of the check, after the world of its setup pose. The check takes its place, the
// lines past the ends of an open path, and the position nearest to a point
static void handle_checked(void)
{
    static const char s_half[] = " mixRotate 0 mixX 0 mixY 0 position 0.5";
    float places[REDDO2D_PATH_PLACES] = {0.0f};
    float position = 0.0f;
    const int read = posed(text_of("", CHECK_VERTICES, s_half)) == REDDO2D_READ;
    cli_check(read &&
                  (EMBED_CALL(reddo2d_path.handle, Reddo2dPoseCfg, .pose_read = &s_pose, .constraint = 0u,
                              .positions_out = places) == REDDO2D_PATH_OPEN) &&
                  near(places[0], 0.0f) && near(places[1], 15.0f) && near(places[3], -30.0f) && near(places[5], 0.0f) &&
                  near(places[7], 30.0f) && near(places[9], 60.0f),
              "the handle is half way along, and the path goes on in a line past each end");
    const int inside = EMBED_CALL(reddo2d_path.nearest, Reddo2dPoseCfg, .pose_read = &s_pose, .constraint = 0u,
                                  .x = 4.0f, .y = 7.5f, .positions_out = &position);
    cli_check(inside && ((position - 0.25f) < 0.001f) && ((0.25f - position) < 0.001f),
              "the nearest position to a point beside the path is a share of its length");
    const int past = EMBED_CALL(reddo2d_path.nearest, Reddo2dPoseCfg, .pose_read = &s_pose, .constraint = 0u, .x = 0.0f,
                                .y = 45.0f, .positions_out = &position);
    cli_check(past && ((position - 1.5f) < 0.001f) && ((1.5f - position) < 0.001f),
              "a point past the end has a position over 1");
    cli_check(EMBED_CALL(reddo2d_path.handle, Reddo2dPoseCfg, .pose_read = &s_pose, .constraint = 1u,
                         .positions_out = places) == REDDO2D_PATH_NONE,
              "a constraint that is not there has no handle");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    paths_checked();
    refusals_checked();
    handle_checked();
    return cli_on_check();
}
