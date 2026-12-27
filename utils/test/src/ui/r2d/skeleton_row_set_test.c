// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_row_set_test.c: the check of the bones and the events whose rows show, with no editor
#include "../../../../../includes/platform/platform.h"

#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_row_set.h"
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

// three bones, a `slot` on the second one, a constraint of the third one, and an event
static const char s_text[] = "skeleton r\nfps 10\nbone root\nbone root.arm\nbone root.leg\nslot root.arm.hand\n"
                             "ik reach bones root.leg target root.arm\nevent step\nanimation walk\ntime 0\n"
                             "root.rotate(deg 0)\nroot.arm.rotate(deg 0)\nroot.arm.hand.rgba(ff0000ff)\n"
                             "reach.mix(0.5)\nroot.arm.hand.draworder(0)\nevent step\nend\n";

// the rows of a tree: the three bones, the `slot`, the constraint and the event, each with its identity
#define CHECK_ROWS 6u
static R2dSkeletonTreeRow s_rows[CHECK_ROWS];
static const unsigned int s_places[CHECK_ROWS] = {0u, 1u, 2u, 0u, 0u, 0u};
static R2dSkeletonRowSet s_set;
static R2dSkeletonRowSet s_other;
static R2dSkeletonRowPlaces s_placed;

#define CHECK_BONE(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at_)

static void set_chosen(const Reddo2dSkeleton *skeleton, const unsigned int *nodes, unsigned int count)
{
    EMBED_CALL(r2d_skeleton_row_set.chosen, R2dSkeletonRowSetCfg, .skeleton_read = skeleton, .rows_read = s_rows,
               .tree_places_read = s_places, .rows = CHECK_ROWS, .nodes_read = nodes, .nodes_count = count,
               .set = &s_set);
    EMBED_CALL(r2d_skeleton_row_set.placed, R2dSkeletonRowSetCfg, .skeleton_read = skeleton, .rows_read = s_rows,
               .tree_places_read = s_places, .rows = CHECK_ROWS, .set_read = &s_set, .places_out = &s_placed,
               .owner = g_r2d_owner);
}

// a bit for each key of the animation that shows. The keys are in the order of their records
static unsigned int keys_shown(const Reddo2dSkeleton *skeleton)
{
    unsigned int shown = 0u;
    for (unsigned int at = 0u; at < skeleton->animations[0].keys; at += 1u)
    {
        const int shows =
            EMBED_CALL(r2d_skeleton_row_set.shows, R2dSkeletonRowSetCfg, .skeleton_read = skeleton,
                       .placed_read = &s_placed, .key_read = &skeleton->keys[skeleton->animations[0].first_key + at]);
        shown |= shows ? (1u << at) : 0u;
    }
    return shown;
}

static void sets_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    static const unsigned int s_kinds[CHECK_ROWS] = {REDDO2D_TREE_BONE, REDDO2D_TREE_BONE,       REDDO2D_TREE_BONE,
                                                     REDDO2D_TREE_SLOT, REDDO2D_TREE_CONSTRAINT, REDDO2D_TREE_EVENT};
    for (unsigned int row = 0u; row < CHECK_ROWS; row += 1u)
    {
        s_rows[row].kind = s_kinds[row];
        s_rows[row].id = 100ULL + row;
    }
    set_chosen(skeleton, EMBED_NULL, 0u);
    cli_check((s_placed.each != 0u) && (keys_shown(skeleton) == 63u), "a set of no record shows each key");
    const unsigned int leg = CHECK_BONE(2u);
    set_chosen(skeleton, &leg, 1u);
    const unsigned int both[2] = {CHECK_BONE(0u), CHECK_BONE(2u)};
    set_chosen(skeleton, both, 2u);
    cli_check((s_set.count == 2u) && (s_set.ids[0] == 102ULL) && (s_set.ids[1] == 100ULL) &&
                  (s_placed.ranks[2] < s_placed.ranks[0]) && (s_placed.ranks[0] < s_placed.ranks[1]) &&
                  (s_placed.places[0] == CHECK_BONE(0u)) && (s_placed.places[1] == CHECK_BONE(2u)),
              "a new bone goes after the bones that the set has, and the places are sorted");
    cli_check(keys_shown(skeleton) == 17u, "the keys of the bones show, with the constraint of the second bone");
    s_other = s_set;
    cli_check(EMBED_CALL(r2d_skeleton_row_set.same, R2dSkeletonRowSetCfg, .set_read = &s_set, .other_read = &s_other),
              "a copy of a set is the same");
    const unsigned int slot = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, 0u);
    set_chosen(skeleton, &slot, 1u);
    cli_check(
        (s_set.count == 1u) && (s_set.ids[0] == 101ULL) && (keys_shown(skeleton) == 14u) &&
            !EMBED_CALL(r2d_skeleton_row_set.same, R2dSkeletonRowSetCfg, .set_read = &s_set, .other_read = &s_other),
        "a slot shows the keys of its bone and those of the draw order");
    const unsigned int event = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, 0u);
    set_chosen(skeleton, &event, 1u);
    cli_check(keys_shown(skeleton) == 32u, "an event shows its own keys");
    s_set.ids[0] = 7ULL;
    EMBED_CALL(r2d_skeleton_row_set.placed, R2dSkeletonRowSetCfg, .skeleton_read = skeleton, .rows_read = s_rows,
               .tree_places_read = s_places, .rows = CHECK_ROWS, .set_read = &s_set, .places_out = &s_placed,
               .owner = g_r2d_owner);
    cli_check(s_placed.each != 0u, "a set whose records the text lost shows each key");
}

// a key of the global values shows with a selected physics constraint, and not with its bone alone
static void sprung_used(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    s_set = (R2dSkeletonRowSet){.count = 0u};
    const unsigned int bone = CHECK_BONE(0u);
    set_chosen(skeleton, &bone, 1u);
    cli_check(keys_shown(skeleton) == 1u, "a bone alone shows its own keys, and none of the global values");
    const unsigned int sway = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, 0u);
    set_chosen(skeleton, &sway, 1u);
    cli_check(keys_shown(skeleton) == 3u, "a physics constraint shows them");
}

// the place of the bone `from` with the pointer on the row `row`. Four bones have 1, 3, 1 and 2 rows from the row 1 on
static unsigned int landed(unsigned int from, unsigned int row)
{
    static const unsigned int s_starts[5] = {1u, 2u, 5u, 6u, 8u};
    return EMBED_CALL(r2d_skeleton_row_set.landed, R2dSkeletonRowSetCfg, .nodes_count = 4u, .starts_read = s_starts,
                      .from = from, .row = row);
}

static void landed_checked(void)
{
    cli_check((landed(0u, 1u) == 0u) && (landed(0u, 3u) == 0u) && (landed(0u, 4u) == 1u) && (landed(0u, 5u) == 2u) &&
                  (landed(0u, 6u) == 2u) && (landed(0u, 7u) == 3u) && (landed(0u, 90u) == 3u),
              "a bone goes down past a longer one where the pointer gets to the last row of that one");
    cli_check((landed(3u, 7u) == 3u) && (landed(3u, 6u) == 2u) && (landed(3u, 5u) == 2u) && (landed(3u, 4u) == 2u) &&
                  (landed(3u, 3u) == 1u) && (landed(3u, 2u) == 0u) && (landed(3u, 0u) == 0u),
              "a bone goes up over each bone whose rows it takes");
}

// the bone `from` of the three bones moved to `to`, with the set placed again
static void bone_moved(const Reddo2dSkeleton *skeleton, const unsigned int *nodes, unsigned int from, unsigned int to)
{
    EMBED_CALL(r2d_skeleton_row_set.moved, R2dSkeletonRowSetCfg, .rows_read = s_rows, .tree_places_read = s_places,
               .rows = CHECK_ROWS, .nodes_read = nodes, .nodes_count = 3u, .from = from, .to = to, .set = &s_set);
    EMBED_CALL(r2d_skeleton_row_set.placed, R2dSkeletonRowSetCfg, .skeleton_read = skeleton, .rows_read = s_rows,
               .tree_places_read = s_places, .rows = CHECK_ROWS, .set_read = &s_set, .places_out = &s_placed,
               .owner = g_r2d_owner);
}

static void moved_used(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    const unsigned int bones[3] = {CHECK_BONE(0u), CHECK_BONE(1u), CHECK_BONE(2u)};
    s_set = (R2dSkeletonRowSet){.count = 0u};
    bone_moved(skeleton, bones, 0u, 2u);
    cli_check((s_placed.each != 0u) && (s_placed.count == 0u) && (s_placed.ranks[1] < s_placed.ranks[2]) &&
                  (s_placed.ranks[2] < s_placed.ranks[0]) && (keys_shown(skeleton) == 63u),
              "with no selection, a drag orders the bones, and each key still shows");
    set_chosen(skeleton, EMBED_NULL, 0u);
    cli_check((s_set.ordered == 1u) && (s_placed.ranks[2] < s_placed.ranks[0]),
              "a selection with no record keeps the order of the drag");
    set_chosen(skeleton, bones, 2u);
    cli_check((s_set.ordered == 0u) && (s_set.count == 2u) && (s_set.ids[0] == 100ULL),
              "a selection of bones takes its own order");
    set_chosen(skeleton, bones, 3u);
    bone_moved(skeleton, bones, 2u, 0u);
    set_chosen(skeleton, bones, 3u);
    cli_check((s_set.ids[0] == 102ULL) && (s_set.ids[1] == 100ULL) && (s_set.ids[2] == 101ULL),
              "a drag moves a selected bone, and the same selection keeps the order");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = sets_used, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text of the check reads");
    static const char s_sprung[] = "skeleton r\nfps 10\nbone root\nphysics sway bone root windGlobal true\n"
                                   "animation walk\ntime 0\nroot.rotate(deg 0)\nphysics wind(2)\nend\n";
    landed_checked();
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_sprung, .length = EMBED_SIZEOF(s_sprung) - 1u,
                     .use = sprung_used, .context = &used, .owner = g_view_owner);
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = moved_used, .context = &used, .owner = g_view_owner);
    return cli_on_check();
}
