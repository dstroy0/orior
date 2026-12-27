// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_related_test.c: the check of the nodes that a node of the tree belongs to or uses, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_tree_related.h"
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

#define BONE(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at_)
#define SLOT(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, at_)
#define ITEM(at_) REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, at_)
#define RULE(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at_)
#define PLAY(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, at_)
#define ROOM 4u

// the bones 1 and 2 are the arm and the goal, and the mesh 0 has the linked mesh 1
static const char s_text[] =
    "skeleton o\nimages art\nbone root\nbone root.arm x 4 length 4\nbone root.goal x 8 skin true\nslot root.arm.cloth\n"
    "ik reach target root.goal bones root.arm\n"
    "slider lift animation wag bone root\nskin default\nattachment root.arm.cloth.sheet mesh hull 3\n"
    "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 4 0 4 4\nend\n"
    "attachment root.arm.cloth.copy linkedmesh parent sheet\nend\nskin red bones root.goal\nend\n"
    "animation wag\nend\n";

static unsigned int s_nodes[ROOM];

// the find of the type `type` from the node `from`, with the bits of the types into `types`. The answer is the count
static unsigned int found(const Reddo2dSkeleton *skeleton, unsigned int from, unsigned int type, unsigned int *types)
{
    R2dSkeletonTreeRelated read = {.from = &from, .from_count = 1u, .type = type, .nodes = s_nodes, .room = ROOM};
    r2d_skeleton_tree_related.found(skeleton, &read);
    *types = read.types;
    return read.count;
}

static void nodes_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    const unsigned int ik = R2D_SKELETON_RELATED_CONSTRAINT + REDDO2D_CONSTRAINT_IK;
    unsigned int types = 0u;
    cli_check((found(skeleton, BONE(1u), ik, &types) == 1u) && (s_nodes[0] == RULE(0u)) && (types == (1u << ik)),
              "a bone gives the constraint that moves it");
    cli_check((found(skeleton, BONE(2u), R2D_SKELETON_RELATED_SKIN, &types) == 1u) &&
                  (types == ((1u << ik) | (1u << R2D_SKELETON_RELATED_SKIN))),
              "a target gives its constraint, and the skin that names it");
    cli_check((found(skeleton, RULE(0u), R2D_SKELETON_RELATED_BONE, &types) == 2u) && (s_nodes[0] == BONE(1u)) &&
                  (s_nodes[1] == BONE(2u)),
              "a constraint gives its bones and its target");
    cli_check((found(skeleton, SLOT(0u), R2D_SKELETON_RELATED_BONE, &types) == 1u) && (s_nodes[0] == BONE(1u)),
              "a slot gives its bone");
    cli_check((found(skeleton, ITEM(0u), R2D_SKELETON_RELATED_MESH, &types) == 1u) && (s_nodes[0] == ITEM(1u)) &&
                  ((types & (1u << R2D_SKELETON_RELATED_SLOT)) != 0u),
              "a mesh gives its linked mesh and its slot");
    cli_check((found(skeleton, ITEM(1u), R2D_SKELETON_RELATED_MESH, &types) == 1u) && (s_nodes[0] == ITEM(0u)),
              "a linked mesh gives its source");
    const unsigned int slider = R2D_SKELETON_RELATED_CONSTRAINT + REDDO2D_CONSTRAINT_SLIDER;
    cli_check((found(skeleton, BONE(0u), slider, &types) == 1u) && (s_nodes[0] == RULE(1u)),
              "a bone gives the slider that reads it");
    cli_check((found(skeleton, PLAY(0u), slider, &types) == 1u) && (s_nodes[0] == RULE(1u)),
              "an animation gives the slider that applies it");
    cli_check((found(skeleton, RULE(1u), R2D_SKELETON_RELATED_BONE, &types) == 1u) && (s_nodes[0] == BONE(0u)),
              "a slider gives its bone");
    cli_check(found(skeleton, BONE(0u), ik, &types) == 0u, "a bone gives no constraint that does not use it");
    const unsigned int both[2] = {BONE(1u), BONE(2u)};
    R2dSkeletonTreeRelated read = {.from = both, .from_count = 2u, .type = ik, .nodes = s_nodes, .room = ROOM};
    r2d_skeleton_tree_related.found(skeleton, &read);
    cli_check(read.count == 1u, "a node goes in once");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = nodes_used, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text reads");
    return cli_on_check();
}
