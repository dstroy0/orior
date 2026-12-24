// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_constraint_picks.c: several constraints as the selection, as in Spine. Ctrl with a press on a
// constraint in the tree puts it into the selection or out of it. The last one in shows its properties, and a paste of
// settings goes to each one of its kind.
//
// Each selected constraint keeps its name. An edit of the text can move the places of the constraints, and the names
// find them again
#include "skeleton_editor_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

_Static_assert(REDDO2D_CONSTRAINTS <= 64u, "skeleton_editor_constraint_picks.c: a word has a bit for each constraint");

// a bit for each selected constraint by its place, and the name of each one
typedef struct
{
    unsigned long long picks;
    char names[REDDO2D_CONSTRAINTS][REDDO2D_CHAIN_BYTES];
} ConstraintPicks;

static ConstraintPicks s_constraint_picks;

unsigned long long skeleton_editor_constraint_picks(void)
{
    return s_constraint_picks.picks;
}

void skeleton_editor_constraint_picks_alone(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int place = editor->constraint_picked;
    s_constraint_picks.picks = 0ULL;
    if (place < REDDO2D_CONSTRAINTS)
    {
        s_constraint_picks.picks = 1ULL << place;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[place], .src = editor->constraint_name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

void skeleton_editor_constraint_picks_followed(const Reddo2dSkeleton *skeleton)
{
    // the names of the last read, while those of this one take their places
    static ConstraintPicks s_last;
    s_last = s_constraint_picks;
    s_constraint_picks.picks = 0ULL;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        if (((s_last.picks >> at) & 1ULL) == 0ULL)
        {
            continue;
        }
        const unsigned int found =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = s_last.names[at]);
        if ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_CONSTRAINT))
        {
            const unsigned int place = REDDO2D_SKELETON_INDEX(found) % REDDO2D_CONSTRAINTS;
            s_constraint_picks.picks |= 1ULL << place;
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[place], .src = s_last.names[at],
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

// the row under Constraints of the constraint at the place `place`, or the count of the rows for none
static unsigned int constraint_picks_row(unsigned int place)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = editor->rows;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        // a constraint under a skin comes before the one under Constraints
        const int own = (editor->tree[row].kind == REDDO2D_TREE_CONSTRAINT) && (editor->tree_places[row] == place);
        found = own ? row : found;
    }
    return found;
}

unsigned int r2d_skeleton_constraint_added(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_CONSTRAINT) ||
        (editor->tree_places[args->at] >= REDDO2D_CONSTRAINTS))
    {
        return editor->rows;
    }
    const unsigned int place = editor->tree_places[args->at];
    const unsigned long long picks = s_constraint_picks.picks ^ (1ULL << place);
    unsigned int row = args->at;
    if (((picks >> place) & 1ULL) == 0ULL)
    {
        // the constraint went out, and the first one of those left shows its properties
        unsigned int left = REDDO2D_NONE;
        for (unsigned int at = REDDO2D_CONSTRAINTS; at > 0u; at -= 1u)
        {
            left = (((picks >> (at - 1u)) & 1ULL) != 0ULL) ? (at - 1u) : left;
        }
        row = constraint_picks_row(left);
    }
    r2d_skeleton_editor_tree_picked(&(R2dSkeletonEditorCfg){.at = row});
    // the pick of one row makes it the selection alone, and the others come back with their names
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_constraint_picks.names[place], .src = editor->tree[args->at].name,
               .cap = REDDO2D_CHAIN_BYTES);
    s_constraint_picks.picks = picks;
    return row;
}

void skeleton_editor_constraint_picks_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long picks = s_constraint_picks.picks;
    // one constraint alone lights by the cursor
    const int several = (picks & (picks - 1ULL)) != 0ULL;
    for (unsigned int row = 0u; several && (row < editor->rows); row += 1u)
    {
        const unsigned int place = editor->tree_places[row];
        const int own = (editor->tree[row].kind == REDDO2D_TREE_CONSTRAINT) && (place < REDDO2D_CONSTRAINTS) &&
                        (((picks >> (place % 64u)) & 1ULL) != 0ULL);
        editor->tree[row].selected = own ? 1u : editor->tree[row].selected;
    }
}
