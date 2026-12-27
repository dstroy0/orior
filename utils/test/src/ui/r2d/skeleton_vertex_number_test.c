// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_vertex_number_test.c: the check of the numbers of the tools on vertices and of the facts of the bones, with
// no editor
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_bone_fact.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_vertex_number.h"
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

// the bone of the box stands at 10, 20, and the middle of the box is 5, 5 past it
static const char s_text[] =
    "skeleton o\nfps 10\nbone root color 112233ff\nbone root.arm x 10 y 20 length 7 name true\n"
    "bone root.leg select false inherit onlyTranslation\nbone root.goal\nslot root.arm.box attachment hit\n"
    "ik reach target root.goal bones root.leg\nskin default\n"
    "attachment root.arm.box.hit boundingbox\nvertices 0 0 10 0 10 10 0 10\nend\nend\n";

static Reddo2dPose s_pose;
static Reddo2dEditVertices s_vertices;

static int near(float number, float other)
{
    return arith_abs_f32(number - other) < 0.01f;
}

// 1 where the tool `tool` takes `from` to `to` by a drag from `press` to `place`, both along x
static int moves(unsigned int tool, const Reddo2dPoseValues *from, const Reddo2dPoseValues *to, float press,
                 const float *place)
{
    const Reddo2dEditMatrix parent = {.a = 1.0f, .d = 1.0f};
    float pressed[2] = {0.0f, 0.0f};
    float moved[2] = {0.0f, 0.0f};
    return EMBED_CALL(r2d_skeleton_vertex_number.moved, R2dSkeletonVertexNumberCfg, .tool = tool,
                      .parent_read = &parent, .from_read = from, .to_read = to, .press_out = pressed,
                      .place_out = moved) &&
           near(pressed[0], press) && near(moved[0], place[0]) && near(moved[1], place[1]);
}

static void numbers_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    static R2dSkeletonBoneFact s_facts[REDDO2D_BONES];
    static R2dSkeletonBoneLook s_looks[REDDO2D_BONES];
    EMBED_CALL(r2d_skeleton_bone_fact.read, R2dSkeletonBoneFactCfg, .skeleton_read = skeleton, .facts_out = s_facts,
               .looks_out = s_looks);
    cli_check(s_facts[0].rooted && !s_facts[1].rooted && (s_looks[0].color == 0x112233ffu),
              "a bone with no parent is a root, and has its color");
    cli_check(s_facts[1].named && s_facts[1].selects && (s_facts[1].length == 7.0f) && !s_facts[1].bound,
              "a bone has its name, its selection and its length");
    cli_check(!s_facts[2].selects && s_facts[2].bound && (s_looks[2].constrained == 1u) &&
                  (s_facts[2].inherit == REDDO2D_INHERIT_ONLY_TRANSLATION),
              "a bone of an ik constraint keeps its inherit");

    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = 0u,
                         .vertices_out = &s_vertices),
              "the box gives its vertices");
    Reddo2dEditDrag drag;
    cli_check(EMBED_CALL(r2d_skeleton_vertex_number.read, R2dSkeletonVertexNumberCfg, .pose_read = &s_pose,
                         .vertices_read = &s_vertices, .setup = 1, .drag_out = &drag) &&
                  near(drag.local.x, 5.0f) && near(drag.local.y, 5.0f) && (drag.local.scale_x == 1.0f),
              "a whole attachment stands at the middle of its vertices, under its bone");
    const unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {2ULL};
    cli_check(EMBED_CALL(r2d_skeleton_vertex_number.read, R2dSkeletonVertexNumberCfg, .pose_read = &s_pose,
                         .vertices_read = &s_vertices, .picks_read = picks, .setup = 1, .drag_out = &drag) &&
                  near(drag.local.x, 10.0f) && near(drag.local.y, 0.0f),
              "a picked vertex gives its own place");
    // the vertex 9 is past the vertices of the box
    const unsigned int pasted[2] = {1u, 9u};
    const float numbers[4] = {3.0f, 4.0f, 0.0f, 0.0f};
    R2dSkeletonVertexPaste paste = {.vertex = pasted, .count = 2u, .places = numbers};
    static float s_places[2u * REDDO2D_EDIT_VERTICES];
    EMBED_CALL(r2d_skeleton_vertex_number.pasted, R2dSkeletonVertexNumberCfg, .pose_read = &s_pose,
               .vertices_read = &s_vertices, .paste_read = &paste, .place_out = s_places);
    cli_check(near(s_places[2], 13.0f) && near(s_places[3], 24.0f) && near(s_places[0], 10.0f) &&
                  near(s_places[1], 20.0f),
              "a paste puts its places on the bone, and each other vertex stays");
    paste.world = 1;
    EMBED_CALL(r2d_skeleton_vertex_number.pasted, R2dSkeletonVertexNumberCfg, .pose_read = &s_pose,
               .vertices_read = &s_vertices, .paste_read = &paste, .place_out = s_places);
    cli_check(near(s_places[2], 3.0f) && near(s_places[3], 4.0f), "a paste of world places takes them as they are");
    s_pose.bones[1].a = 0.0f;
    cli_check(!EMBED_CALL(r2d_skeleton_vertex_number.read, R2dSkeletonVertexNumberCfg, .pose_read = &s_pose,
                          .vertices_read = &s_vertices, .setup = 1, .drag_out = &drag),
              "a bone with no scale gives no numbers");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = numbers_used, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text reads");
    const Reddo2dPoseValues from = {.scale_x = 2.0f, .scale_y = 1.0f};
    Reddo2dPoseValues to = {.x = 3.0f, .y = 4.0f, .rotation = 90.0f, .scale_x = 4.0f, .scale_y = 1.0f};
    cli_check(moves(REDDO2D_TOOL_TRANSLATE, &from, &to, 64.0f, (const float[2]){67.0f, 4.0f}),
              "a new place is a drag by its way");
    cli_check(moves(REDDO2D_TOOL_ROTATE, &from, &to, 64.0f, (const float[2]){0.0f, 64.0f}),
              "a new rotation is a drag round the origin");
    cli_check(moves(REDDO2D_TOOL_SCALE, &from, &to, 64.0f, (const float[2]){128.0f, 64.0f}),
              "a new scale is a drag by its share");
    const Reddo2dPoseValues flat = {.scale_x = 0.0f, .scale_y = 1.0f};
    cli_check(!moves(REDDO2D_TOOL_SCALE, &flat, &to, 64.0f, (const float[2]){128.0f, 64.0f}),
              "a scale of 0 takes no new scale");
    return cli_on_check();
}
