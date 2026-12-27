// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_weight_act_test.c: the check of the actions on weights and of the bones list, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_weight_act.h"
#include "../../../../../ui/r2d/skeleton/skeleton_weight_list.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the bones stand at the two sides of the box
static const char s_text[] = "skeleton o\nfps 10\nbone root\nbone root.arm x 0 y 5 length 1\n"
                             "bone root.leg x 10 y 5 length 1\nslot root.box attachment hit\nskin default\n"
                             "attachment root.box.hit boundingbox\nvertices 0 0 10 0 10 10 0 10\nend\nend\n";

static Reddo2dPose s_pose;
static Reddo2dEditVertices s_plain;
static Reddo2dEditVertices s_bound;
static Reddo2dEditVertices s_made;
static Reddo2dEditWeights s_table;
static Reddo2dEditWeights s_room;
static Reddo2dEditWeights s_copied;

// the action `action` on the vertices `from` with the selected bones `picks`, and its vertices into `into`
static int acted(unsigned int action, const Reddo2dEditVertices *from, unsigned long long picks,
                 Reddo2dEditVertices *into)
{
    static char s_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES] = {"root.leg", "nothing"};
    static const unsigned long long s_bits[REDDO2D_BONES / 64u] = {6ULL};
    static const unsigned long long s_vertices[REDDO2D_EDIT_VERTEX_WORDS] = {1ULL};
    const R2dSkeletonWeightsWork work = {.action = action, .from = 0u, .to = 1u};
    return EMBED_CALL(r2d_skeleton_weight_act.changed, R2dSkeletonWeightActCfg, .work_read = &work,
                      .pose_read = &s_pose, .vertices_read = from, .vertices_out = into, .bone_picks = picks,
                      .most = 1u, .bound_read = s_bits, .other_read = &s_copied, .names = s_names,
                      .copied_picks_read = s_vertices, .vertex_picks = EMBED_NULL, .made_out = &s_table,
                      .room_out = &s_room, .owner = g_view_owner);
}

static void weights_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = 0u,
                         .vertices_out = &s_plain),
              "the box gives its vertices");
    cli_check(acted(R2D_SKELETON_WEIGHTS_BIND, &s_plain, 0ULL, &s_bound) && (s_table.bones == 2u) &&
                  (s_table.bone[0] == 1u) && (s_table.bone[1] == 2u),
              "Bind binds the bones that it has");
    cli_check(!acted(R2D_SKELETON_WEIGHTS_REMOVE, &s_bound, 0ULL, &s_made),
              "Remove with no selected bone does nothing");
    cli_check(acted(R2D_SKELETON_WEIGHTS_REMOVE, &s_bound, 1ULL, &s_made) && (s_table.bones == 1u) &&
                  (s_table.bone[0] == 2u),
              "Remove takes the selected bone out");
    cli_check(acted(R2D_SKELETON_WEIGHTS_ORDER, &s_bound, 0ULL, &s_made) && (s_table.bone[0] == 2u),
              "a new place in the list moves the bone");
    cli_check(!acted(R2D_SKELETON_WEIGHTS_AUTO, &s_plain, 0ULL, &s_made), "Auto needs a bone");

    // the copy has a bone that the skeleton does not have
    s_copied.bones = 2u;
    cli_check(acted(R2D_SKELETON_WEIGHTS_BONES_PASTE, &s_plain, 0ULL, &s_made) && (s_table.bones == 1u) &&
                  (s_table.bone[0] == 2u),
              "a paste of bones binds those that the skeleton has");
    cli_check(!acted(R2D_SKELETON_WEIGHTS_BONES_PASTE, &s_bound, 0ULL, &s_made), "a bone of the list is not new");
    cli_check(!acted(R2D_SKELETON_WEIGHTS_PASTE, &s_bound, 0ULL, &s_made), "a paste of weights needs each bone");

    cli_check(acted(R2D_SKELETON_WEIGHTS_ORDER, &s_bound, 0ULL, &s_made), "the table of the box comes back");
    s_copied = s_table;
    for (unsigned int vertex = 0u; vertex < s_copied.vertices; vertex += 1u)
    {
        s_copied.weight[vertex][0] = 0.25f;
        s_copied.weight[vertex][1] = 0.75f;
    }
    cli_check(acted(R2D_SKELETON_WEIGHTS_STROKE, &s_made, 0ULL, &s_bound) && (s_table.weight[2][1] == 0.75f),
              "a stroke gives its weights");
    cli_check(acted(R2D_SKELETON_WEIGHTS_PRUNE, &s_bound, 0ULL, &s_made) && (s_table.weight[2][0] == 0.0f) &&
                  (s_table.weight[2][1] == 1.0f),
              "Prune leaves one bone on each vertex");
}

static void list_checked(void)
{
    static char s_names[3][REDDO2D_CHAIN_BYTES] = {"root", "root.arm", "root.leg"};
    static char s_others[3][REDDO2D_CHAIN_BYTES] = {"root.leg", "root.tail", "root"};
    static R2dSkeletonWeightsLock s_locks[R2D_SKELETON_WEIGHTS_LOCKS];
    R2dSkeletonWeightListCfg list = {.names = s_names, .count = 3u, .slot = "box", .item = "hit", .locks = s_locks};
    list.bone = 1u;
    list.lock_count = r2d_skeleton_weight_list.turned(&list);
    list.bone = 2u;
    list.lock_count = r2d_skeleton_weight_list.turned(&list);
    cli_check((list.lock_count == 2u) && (r2d_skeleton_weight_list.locked(&list) == 6ULL), "a lock goes on a bone");
    list.item = "other";
    cli_check(r2d_skeleton_weight_list.locked(&list) == 0ULL, "a lock belongs to one attachment");
    list.item = "hit";
    list.bone = 1u;
    list.lock_count = r2d_skeleton_weight_list.turned(&list);
    cli_check((list.lock_count == 1u) && (r2d_skeleton_weight_list.locked(&list) == 4ULL), "a lock goes off");
    list.lock_count = R2D_SKELETON_WEIGHTS_LOCKS;
    cli_check(r2d_skeleton_weight_list.turned(&list) == R2D_SKELETON_WEIGHTS_LOCKS, "a full table takes no lock");

    list.other_names = s_others;
    list.others = 3u;
    list.picks = 3ULL;
    cli_check(r2d_skeleton_weight_list.named(&list) == 4ULL, "a selected bone is the bone of its name");
    static char s_copies[3][REDDO2D_CHAIN_BYTES];
    list.other_names = s_copies;
    list.picks = 4ULL;
    cli_check(
        (r2d_skeleton_weight_list.copied(&list) == 1u) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_copies[0], .other = "root.leg", .cap = REDDO2D_CHAIN_BYTES),
        "a copy takes the selected bones");
    list.picks = 0ULL;
    cli_check(r2d_skeleton_weight_list.copied(&list) == 0u, "a copy with no selected bone takes none");
    list.every = 1;
    cli_check(r2d_skeleton_weight_list.copied(&list) == 3u, "a copy of the whole list takes each bone");

    const unsigned int lines[3] = {3u, 4u, 5u};
    list.lines_read = lines;
    list.weights_read = &s_copied;
    list.bone = 1u;
    list.picks = 2ULL;
    list.locked = 1ULL;
    const R2dSkeletonWeightsRow row = r2d_skeleton_weight_list.row(&list);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.name, .other = "arm", .cap = REDDO2D_CHAIN_BYTES) &&
                  (row.line == 4u) && (row.picked == 1u) && (row.locked == 0u) && (row.has == 1u),
              "a row has the last part of the name of its bone");
    const unsigned char places[3] = {2u, 0u, 1u};
    unsigned char shared[3] = {9u, 9u, 9u};
    list.places_read = places;
    list.places_out = shared;
    list.common = 1ULL;
    r2d_skeleton_weight_list.shared(&list);
    cli_check((shared[0] == 0u) && (shared[1] == 0u) && (shared[2] == 1u),
              "a bone that some attachment lacks has no place");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = weights_used, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text reads");
    list_checked();
    return cli_on_check();
}
