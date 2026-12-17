// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_error.c: the engine's latch of its first error. It is C so that every program that links the crystal's C
// pieces, arto among them, latches through the one copy
#include "engine_crystal.h"
#include "memoria_operor/memoria_operor.h"

static EngineError s_engine_error;

void engine_error_latch(const EngineError *error)
{
    if ((error->type != ENGINE_ERROR_NONE) && (s_engine_error.type == ENGINE_ERROR_NONE))
    {
        s_engine_error = *error;
    }
}

void engine_error_read(EngineError *error)
{
    *error = s_engine_error;
}

void engine_error_clear(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_engine_error, .bytes = sizeof(s_engine_error), .val = 0);
}
