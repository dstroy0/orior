// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_pool_check.h: the pool of a check that runs the game editor. The compositor of a game with lights takes a cell
// for each processor. A new view stands beside the old one until it is whole. The pool of a check without this file
// has 159 MiB for them, and the pool of r2d has more than 2 GiB (ui/r2d/main.c). One file of a check includes this
#ifndef GAME_POOL_CHECK_H
#define GAME_POOL_CHECK_H
#include "../../../../../includes/platform/platform.h"
#include "locus_carcerum/locus_carcerum.h"

// the pool whole, with the regions of the temporary tier. The system gives a page only where the check writes it
#define GAME_CHECK_POOL_BYTES (3ULL << 30u)

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return GAME_CHECK_POOL_BYTES - (unsigned long long)MMGR_CARCER_REGION_AREA;
}

#endif
