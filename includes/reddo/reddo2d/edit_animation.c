// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_animation.c: New Animation of Spine. The new animation takes the name `animation`, or `animation` and the first
// number from 2 that no other thing has. Its block has no keys, and goes at the end of the text
#include "edit_internal.h"

// the stem of the name of a new animation
#define ANIMATION_STEM "animation"

int reddo2d_edit_animation_made(const Reddo2dEditCfg *args)
{
    char name[REDDO2D_CHAIN_BYTES];
    if (!edit_name_free(args->skeleton_read, ANIMATION_STEM, 1u, name))
    {
        return 0;
    }
    mmgr_line_put(args->out, "animation ");
    statement_name_put(args->out, name);
    mmgr_line_put(args->out, "\nend\n");
    *args->lines_out = 0u;
    return mmgr_line_ok(args->out) ? 1 : 0;
}
