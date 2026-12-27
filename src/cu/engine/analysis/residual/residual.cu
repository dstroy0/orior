// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "memoria_operor/memoria_operor.h"
#include "residual.h"

#define RESIDUAL_CHECK(condition_, evacaddr_, error_, type_)                                                           \
    engine_error_check((condition_), (type_), ENGINE_MODULE_RESIDUAL, (unsigned int)__LINE__,                          \
                       (const void *)(evacaddr_), (error_))

extern "C" long residual_program(const EngineResidualRequest *request, EngineStep program[RESIDUAL_STEPS])
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return RESIDUAL_ERROR;
    }
    EngineError *const error = request->error;
    if (!RESIDUAL_CHECK(program != EMBED_NULL, &program, error, ENGINE_ERROR_REQUEST))
    {
        return RESIDUAL_ERROR;
    }
    // an odd smooth order moves the centers of both terms half a voxel alike. An odd background order would move that
    // of the wide term alone, and the subtraction of the two would be half a voxel apart
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        if (!RESIDUAL_CHECK((request->background_orders[axis] & 1u) == 0u, &request->background_orders[axis], error,
                            ENGINE_ERROR_REQUEST))
        {
            return RESIDUAL_ERROR;
        }
    }
    // the background's gain: its order on each axis and 2 bits for each of its spaced pairs
    unsigned long long gain = 0ULL;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        gain += request->background_orders[axis];
        for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
        {
            gain += 2ULL * request->background_spaced[axis][spacing];
        }
    }
    if (!RESIDUAL_CHECK(gain <= 0xFFFFFFFFULL, request->background_spaced, error, ENGINE_ERROR_REQUEST))
    {
        return RESIDUAL_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = program, .bytes = RESIDUAL_STEPS * EMBED_SIZEOF(EngineStep), .val = 0);
    unsigned int at = 0u;
    // the comb runs before the save, and both terms take it alike
    program[at].operation = ENGINE_COMB;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program[at].orders, .src = request->comb,
               .bytes = EMBED_SIZEOF(program[at].orders));
    at += 1u;
    program[at].operation = ENGINE_SMOOTH;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program[at].orders, .src = request->smooth_orders,
               .bytes = EMBED_SIZEOF(program[at].orders));
    at += 1u;
    for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
    {
        program[at].operation = ENGINE_SPACED;
        program[at].shift = spacing;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            program[at].orders[axis] = request->smooth_spaced[axis][spacing];
        }
        at += 1u;
    }
    program[at].operation = ENGINE_SAVE;
    at += 1u;
    program[at].operation = ENGINE_SMOOTH;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = program[at].orders, .src = request->background_orders,
               .bytes = EMBED_SIZEOF(program[at].orders));
    at += 1u;
    for (unsigned int spacing = 0u; spacing < ENGINE_SPACINGS; spacing += 1u)
    {
        program[at].operation = ENGINE_SPACED;
        program[at].shift = spacing;
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            program[at].orders[axis] = request->background_spaced[axis][spacing];
        }
        at += 1u;
    }
    program[at].operation = ENGINE_SCALE_SUBTRACT;
    // the gain has a bound at or below `2^32 - 1` above, and narrows to unsigned int exactly
    program[at].shift = (unsigned int)gain;
    return (long)RESIDUAL_STEPS;
}
