// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_mesh_test.c: the check of the vertices of a mesh in the world. A mesh with no weights goes through the matrix of
// the bone of its `slot`. A vertex with weights is the sum of its places through its bones, by their weights. A linked
// mesh takes the vertices of its parent. A deform key adds to the vertices, from the key to the next key, and to the
// weights of a mesh with weights. A `slot` with no mesh, or too little room, gives no vertices
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// the skeleton of the check
static const char s_text[] = "skeleton cloth\n"
                             "bone root x 10 y 20\n"
                             "bone root.arm x 10\n"
                             "slot root.body attachment sheet\n"
                             "slot root.cloth attachment bent\n"
                             "slot root.mark attachment dot\n"
                             "slot root.arm.far attachment echo\n"
                             "skin default\n"
                             "attachment root.body.sheet mesh\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.body.copy linkedmesh parent sheet\n"
                             "attachment root.body.own linkedmesh parent sheet timelines false\n"
                             "attachment root.cloth.bent mesh\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 1 root 1 2 1 2 root 4 0 0.5 root.arm -6 0 0.5 1 root.arm 0 4 1\n"
                             "end\n"
                             "attachment root.arm.far.echo linkedmesh parent sheet slot root.body\n"
                             "attachment root.mark.dot point\n"
                             "end\n"
                             "skin red\n"
                             "attachment root.body.sheet mesh\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "end\n"
                             "animation wave\n"
                             "time 0\n"
                             "root.body.deform(sheet offset 2)\n"
                             "vertices 2 2\n"
                             "root.body.deform(sheet skin red offset 4)\n"
                             "vertices 6\n"
                             "root.body.deform(own)\n"
                             "vertices 0 3\n"
                             "root.cloth.deform(bent offset 2)\n"
                             "vertices 2 0\n"
                             "time 1\n"
                             "root.body.deform(sheet)\n"
                             "end\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// The text of the check read into the skeleton. The answer is the answer of the read
static unsigned int read_of(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text,
                                            .length = length_of(s_text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length_of(s_text),
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
}

// The setup pose of the skeleton, then the animation at `time` where `time` is 0 or more, put in the world
static void posed_at(double time)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    if (time >= 0.0)
    {
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = time);
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
}

// whether two numbers are within a thousandth of each other
static int near(float one, float other)
{
    return ((one - other) < 1e-3f) && ((other - one) < 1e-3f);
}

// Whether the vertices of the `slot` `slot` are the three places of `expected`, x and y of each
static int vertices_are(unsigned int slot, const float *expected)
{
    float positions[16];
    const unsigned int count = EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = &s_pose, .slot = slot,
                                          .positions_out = positions, .room = 16u);
    int same = count == 3u;
    for (unsigned int at = 0u; same && (at < 6u); at += 1u)
    {
        same = near(positions[at], expected[at]);
    }
    return same;
}

static void meshes_checked(void)
{
    cli_check(read_of() == REDDO2D_READ, "the skeleton of the meshes reads");
    posed_at(-1.0);
    static const float sheet[] = {10.0f, 20.0f, 14.0f, 20.0f, 10.0f, 24.0f};
    cli_check(vertices_are(0u, sheet), "a mesh with no weights goes through the bone of its `slot`");
    static const float bent[] = {11.0f, 22.0f, 14.0f, 20.0f, 20.0f, 24.0f};
    cli_check(vertices_are(1u, bent), "a vertex with weights is the sum of its places through its bones");
    const unsigned int copy = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
                                         .skin = 0u, .slot = 0u, .name = "copy");
    s_pose.slots[0].attachment = copy;
    cli_check(vertices_are(0u, sheet), "a linked mesh takes the vertices of its parent");
}

// the animation at the time 0 on the setup pose, with the attachment `name` of the skin `skin` on the first `slot`
static void attached_at(unsigned int skin, const char *name)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    s_pose.slots[0].attachment = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg,
                                            .skeleton_read = &s_skeleton, .skin = skin, .slot = 0u, .name = name);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = 0.0);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
}

static void deforms_checked(void)
{
    posed_at(0.5);
    static const float sheet[] = {10.0f, 20.0f, 15.0f, 21.0f, 10.0f, 24.0f};
    cli_check(vertices_are(0u, sheet), "a deform key adds to the vertices from its offset, halfway to the next key");
    static const float bent[] = {11.0f, 22.0f, 15.0f, 20.0f, 20.0f, 24.0f};
    cli_check(vertices_are(1u, bent), "a deform of a mesh with weights adds to one weight, and the last key holds");
    posed_at(1.0);
    static const float rest[] = {10.0f, 20.0f, 14.0f, 20.0f, 10.0f, 24.0f};
    cli_check(vertices_are(0u, rest), "a deform key that gives no values adds 0");
    static const float red[] = {10.0f, 20.0f, 14.0f, 20.0f, 16.0f, 24.0f};
    attached_at(1u, "sheet");
    cli_check(vertices_are(0u, red), "a deform key with a skin moves the mesh of that skin alone, at the same time");
    static const float copy[] = {10.0f, 20.0f, 16.0f, 22.0f, 10.0f, 24.0f};
    static const float echo[] = {20.0f, 20.0f, 26.0f, 22.0f, 20.0f, 24.0f};
    posed_at(0.0);
    cli_check(vertices_are(3u, echo),
              "a linked mesh in another `slot` moves with the keys of its parent, on its own bone");
    attached_at(0u, "copy");
    cli_check(vertices_are(0u, copy), "a linked mesh with its timelines true moves with the keys of its parent");
    static const float own[] = {10.0f, 23.0f, 14.0f, 20.0f, 10.0f, 24.0f};
    attached_at(0u, "own");
    cli_check(vertices_are(0u, own), "a linked mesh with its timelines false moves with keys of its own");
}

static void refusals_checked(void)
{
    posed_at(-1.0);
    float positions[4];
    cli_check(EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = &s_pose, .slot = 0u,
                         .positions_out = positions, .room = 4u) == 0u,
              "a mesh with too little room gives no vertices");
    cli_check(EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = &s_pose, .slot = 2u,
                         .positions_out = positions, .room = 4u) == 0u,
              "a `slot` with no mesh gives no vertices");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    meshes_checked();
    deforms_checked();
    refusals_checked();
    return cli_on_check();
}
