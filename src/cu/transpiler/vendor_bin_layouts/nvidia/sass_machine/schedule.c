// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schedule.c: the schedule of an operation from its name alone.
#include "../../../../../../includes/platform/platform.h"
#include "../sass_machine.h"
#include "cellularum_laboro/cellularum_laboro.h"

// 1 where `names`, `count` of them, holds a name that is the `length` bytes at the head of `operation`
static int schedule_named_in(const char *const *names, unsigned int count, const char *operation, size_t length)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[at], .cap = PLATFORM_TEXT_TO_TERMINATOR) == length) &&
            (EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = operation, .cap = length, .other = names[at],
                        .ci = EMBED_FALSE) >= length))
        {
            return 1;
        }
    }
    return 0;
}

unsigned int sass_operation_schedule_named(const char *operation)
{
    // The names before the first dot that NVIDIA's compiler gives a write barrier at every place, or a read barrier.
    static const char *const s_late[] = {"LDG", "LDS", "S2R", "S2UR", "F2I", "I2F", "MUFU", "ATOMG"};
    static const char *const s_store[] = {"STG", "STS", "STL", "ST", "RED"};
    const size_t base = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operation,
                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".");
    if (schedule_named_in(s_late, (unsigned int)(sizeof(s_late) / sizeof(s_late[0])), operation, base))
    {
        return SASS_SCHEDULE_LATE;
    }
    if (schedule_named_in(s_store, (unsigned int)(sizeof(s_store) / sizeof(s_store[0])), operation, base))
    {
        return SASS_SCHEDULE_STORE;
    }
    return SASS_SCHEDULE_FIXED;
}
