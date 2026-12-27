// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_constraint_picks_test.c: the check of the selected constraints, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_constraint_picks.h"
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

static R2dSkeletonConstraintPicks s_picks;

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    R2dSkeletonConstraintPicksCfg alone = {.place = 3u, .name = "aim", .picks_out = &s_picks};
    r2d_skeleton_constraint_picks.alone(&alone);
    cli_check((s_picks.picks == 8ULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_picks.names[3], .other = "aim",
                                                    .cap = REDDO2D_CHAIN_BYTES),
              "one constraint is the selection, with its name");
    R2dSkeletonTreeRow rows[4] = {{.kind = REDDO2D_TREE_CONSTRAINT},
                                  {.kind = REDDO2D_TREE_CONSTRAINT},
                                  {.kind = REDDO2D_TREE_BONE},
                                  {.kind = REDDO2D_TREE_BONE, .selected = 1u}};
    static const unsigned int s_places[4] = {3u, 2u, 3u, 0u};
    EMBED_CALL(r2d_skeleton_constraint_picks.lit, R2dSkeletonConstraintPicksCfg, .rows_out = rows, .count = 4u,
               .places_read = s_places, .picks_read = &s_picks);
    cli_check((rows[0].selected == 1u) && (rows[1].selected == 0u) && (rows[2].selected == 0u) &&
                  (rows[3].selected == 1u),
              "the row of the constraint lights, and the other rows stay");
    // two constraints of one name, and the later one is the selection
    static Reddo2dConstraint s_constraints[2] = {{.name = "aim", .kind = REDDO2D_CONSTRAINT_TRANSFORM},
                                                 {.name = "aim", .kind = REDDO2D_CONSTRAINT_PHYSICS}};
    const Reddo2dSkeleton skeleton = {.constraints = s_constraints, .count = {.constraints = 2u}};
    static R2dSkeletonConstraintPicks s_last;
    alone.place = 1u;
    alone.picks_out = &s_last;
    r2d_skeleton_constraint_picks.alone(&alone);
    EMBED_CALL(r2d_skeleton_constraint_picks.followed, R2dSkeletonConstraintPicksCfg, .skeleton_read = &skeleton,
               .picks_read = &s_last, .picks_out = &s_picks);
    cli_check(s_picks.picks == 2ULL, "the selection stays on its constraint where another kind has the name too");
    alone.picks_out = &s_picks;
    alone.place = REDDO2D_NONE;
    r2d_skeleton_constraint_picks.alone(&alone);
    cli_check(s_picks.picks == 0ULL, "no constraint is an empty selection");
    return cli_on_check();
}
