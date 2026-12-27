// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_error.c: the latch of a program's first error. It is C so that every program that links the crystal's C
// pieces, arto among them, latches through the one copy
#include "embed_atomic.h"
#include "entry_crystal.h"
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_engine_error, .bytes = EMBED_SIZEOF(s_engine_error), .val = 0);
}

// 1 once the program asked its run to stop
static embed_atomic_u32 s_stop_asked = EMBED_ATOMIC_INIT(0u);

void entry_stop_ask(void)
{
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_stop_asked, 1u);
}

int entry_stop_asked(void)
{
    return EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_stop_asked) != 0u;
}

int entry_going(EngineError *error)
{
    return ENGINE_CHECK(entry_stop_asked() == 0, &s_stop_asked, error, ENGINE_ERROR_REQUEST);
}
