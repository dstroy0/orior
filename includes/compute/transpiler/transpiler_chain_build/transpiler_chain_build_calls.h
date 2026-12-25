// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_chain_build_calls.h: the part of chain_build.h that the platform and the shared headers under includes/
// use. The engine includes it too
#ifndef TRANSPILER_CHAIN_BUILD_CALLS_H
#define TRANSPILER_CHAIN_BUILD_CALLS_H
#include "../../engine/engine_precept_value/engine_precept_value_calls.h"
#include "../../engine/engine_precepts/engine_precepts_calls.h"
#include "../transpiler_ladder/transpiler_ladder_calls.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the max nodes that a chain holds. One node means that the target has the operator outright. Two and three are the
// arrangements worth a weigh against one another
#define CHAIN_NODES 3u
// the max chains that the program keeps for one relation
#define CHAIN_MAX 2048u
// how many words past the cases the program puts an arrangement with before it keeps it
#define CHAIN_SWEEP 512u

    typedef struct
    {
        PreceptNode node[CHAIN_NODES];
        unsigned int nodes;
    } Chain;

    typedef struct
    {
        Chain chain[CHAIN_MAX];
        unsigned int chains;
        // arrangements that answered every case and had nowhere to go
        unsigned int over;
        // arrangements tried
        unsigned int tried;
        // arrangements the cases alone let through: all a ladder that stopped at its own cases would contain
        unsigned int fitted;
    } ChainSet;

    // Every chain of at max CHAIN_NODES nodes that answers `cases` and the relation that they belong to, into `set`.
    // The return is the count kept. The call finds shorter chains first, thus a set that fills holds the shortest
    // arrangements that exist
    unsigned int chain_build(ChainSet *set, const LadderQuestion *cases, unsigned int count);

    // `set` put into a new order, from `seed`.
    //
    // The walk finds arrangements in the order that it walks them, and that order is a bias of the walk. Where the
    // program times them in that order, the reading of a chain carries where it sat. The first of a run pays for a cold
    // part, and the rest do not, thus an arrangement that always runs first always reads slow. A shuffle washes that
    // out over runs, and leaves the difference between the arrangements. A cost from one run is a reading. A cost from
    // many runs, each in a different order, is a preference
    void chain_shuffle(ChainSet *set, unsigned int seed);

    // `chain` written into `text`, which has room for `room`, as the operator applied to its operands. The count
    // written, and 0 with the text empty where it does not fit
    unsigned int chain_text(const Chain *chain, char *text, unsigned int room);

#ifdef __cplusplus
}
#endif

#endif
