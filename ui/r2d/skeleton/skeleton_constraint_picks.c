// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_constraint_picks.c: the selected constraints by their places and their names
#include "skeleton_constraint_picks.h"

#include "cellularum_laboro/cellularum_laboro.h"

_Static_assert(REDDO2D_CONSTRAINTS <= 64u, "skeleton_constraint_picks.c: a word has a bit for each constraint");

void r2d_skeleton_constraint_picks_alone(const R2dSkeletonConstraintPicksCfg *args)
{
    args->picks_out->picks = 0ULL;
    if (args->place < REDDO2D_CONSTRAINTS)
    {
        args->picks_out->picks = 1ULL << args->place;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->picks_out->names[args->place], .src = args->name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

void r2d_skeleton_constraint_picks_followed(const R2dSkeletonConstraintPicksCfg *args)
{
    args->picks_out->picks = 0ULL;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        const char *const name = args->picks_read->names[at];
        const int picked = ((args->picks_read->picks >> at) & 1ULL) != 0ULL;
        // Two constraints of different kinds can have one name. The one at the same place comes first
        const int stays = picked && (at < args->skeleton_read->count.constraints) &&
                          EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->skeleton_read->constraints[at].name,
                                     .other = name, .cap = REDDO2D_CHAIN_BYTES);
        const unsigned int named =
            picked ? EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                                .name = name, .scopes = REDDO2D_SCOPE_CONSTRAINTS)
                   : REDDO2D_NONE;
        const unsigned int found = stays ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at) : named;
        if ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_CONSTRAINT))
        {
            const unsigned int place = REDDO2D_SKELETON_INDEX(found) % REDDO2D_CONSTRAINTS;
            args->picks_out->picks |= 1ULL << place;
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->picks_out->names[place], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

void r2d_skeleton_constraint_picks_lit(const R2dSkeletonConstraintPicksCfg *args)
{
    for (unsigned int row = 0u; row < args->count; row += 1u)
    {
        const unsigned int place = args->places_read[row];
        const int own = (args->rows_out[row].kind == REDDO2D_TREE_CONSTRAINT) && (place < REDDO2D_CONSTRAINTS) &&
                        (((args->picks_read->picks >> (place % 64u)) & 1ULL) != 0ULL);
        args->rows_out[row].selected = own ? 1u : args->rows_out[row].selected;
    }
}
