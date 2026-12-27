// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef CHAIN_BUILD_H
#define CHAIN_BUILD_H

// Every arrangement of primitives that gives a relation.
//
// An operator is a chain, and a chain can take a new arrangement. A person who writes a compiler affords one
// arrangement for each operator, because a person must write it. Nobody writes these. The program keeps every
// arrangement that works, and a job takes the one that suits it. Cost separates the arrangements, and the program
// measures cost on the target. This file has the part of the work that finds them.
//
// The program keeps a chain when it answers every case of the relation. The cases are arithmetic, and the chain runs
// over them here, with no target. A chain that fails a case is wrong everywhere, and there is no reason to query a
// target about it. A chain that passes is a candidate that the target can or cannot write.

#include "../../../../../../includes/compute/transpiler/transpiler_chain_build/transpiler_chain_build_calls.h"
#include "../../../rmc/precept_value.h"
#include "../counterexample/ladder.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The same, with `swept` to tell whether the call puts an arrangement with words past the cases before it keeps it.
    // A set built with no sweep holds every arrangement that fits the cases, and nothing shows which of those is the
    // relation. That is a reading of how much the own cases of the ladder decide, and it is not a set to derive from
    unsigned int chain_build_cases(ChainSet *set, const LadderQuestion *cases, unsigned int count, int swept);

#ifdef __cplusplus
}
#endif

#endif
