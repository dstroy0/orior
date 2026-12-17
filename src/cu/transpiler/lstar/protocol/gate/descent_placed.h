// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DESCENT_PLACED_H
#define DESCENT_PLACED_H
// The cases that the descent places for a relation, and its verdict on each arrangement.
//
// The arrangements are those that chain_build keeps against the ladder's cases of the relation, with no sweep. The
// needle is those cases, then the words of the sweep. The oracle answers whether an arrangement gives a case the word
// that the relation gives it. The descent is orior's own (orior_steer_spawn_coarms), resumed until it places no case.
// A target that runs every arrangement over the placed cases alone leaves located what the descent leaves located.
#include "chain_build.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the max cases that the descents of one relation place
#define DESCENT_PLACED_MAX 256u

// One relation's descent: the arrangements, 1 at each that the descent leaves located, and the cases that it placed.
// Each case is its two words and the word that the relation gives them
typedef struct
{
    ChainSet fitted;
    unsigned char located[CHAIN_MAX];
    unsigned int word[DESCENT_PLACED_MAX][3];
    unsigned int placed;
} DescentPlaced;

// The descent of the ladder's relation `anchor` into `descent`. The return is the count of arrangements, 0 where none
// fits the ladder's cases or the relation has none of two words
unsigned int descent_placed(unsigned int anchor, DescentPlaced *descent);

#ifdef __cplusplus
}
#endif

#endif
