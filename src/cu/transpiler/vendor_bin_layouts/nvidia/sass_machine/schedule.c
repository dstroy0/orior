// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schedule.c: the schedule of an operation, from its name and from what the part answered of it.
#include "../../../../../../includes/platform/platform.h"
#include "../sass_machine.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "sass_machine_internal.h"
#include "verba_scribo/verba_linea.h"

// 1 where `names`, `count` of them, holds a name that is the `length` bytes at the head of `operation`
static int schedule_named_in(const char *const *names, unsigned int count, const char *operation, embed_word length)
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
    static const char *const s_late[] = {"LDG", "LDS", "LDC", "S2R", "S2UR", "F2I", "I2F", "MUFU", "ATOMG"};
    static const char *const s_store[] = {"STG", "STS", "STL", "ST", "RED"};
    const embed_word base = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operation,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".");
    if (schedule_named_in(s_late, (unsigned int)(EMBED_SIZEOF(s_late) / EMBED_SIZEOF(s_late[0])), operation, base))
    {
        return SASS_SCHEDULE_LATE;
    }
    if (schedule_named_in(s_store, (unsigned int)(EMBED_SIZEOF(s_store) / EMBED_SIZEOF(s_store[0])), operation, base))
    {
        return SASS_SCHEDULE_STORE;
    }
    return SASS_SCHEDULE_FIXED;
}

// 1 where `machine` holds `operation`, with its modifiers, among the operations that the part answered late
static int schedule_answered_late(const SassMachine *machine, const char *operation)
{
    for (unsigned int at = 0u; at < machine->lates; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = machine->late[at], .ci = EMBED_FALSE))
        {
            return 1;
        }
    }
    return 0;
}

unsigned int sass_operation_schedule(const SassMachine *machine, const char *operation, unsigned int *soonest)
{
    *soonest = SASS_STALL_MAX_LEN;
    const unsigned int named = sass_operation_schedule_named(operation);
    if (named != SASS_SCHEDULE_FIXED)
    {
        return named;
    }
    // the part answered a read of the result after the longest stall that did not get it
    if (schedule_answered_late(machine, operation))
    {
        return SASS_SCHEDULE_LATE;
    }
    int answered = 0;
    unsigned int most = 0u;
    for (unsigned int at = 0u; at < machine->soonests; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = machine->soonest[at].operation, .ci = EMBED_FALSE))
        {
            answered = 1;
            most = (machine->soonest[at].stall > most) ? machine->soonest[at].stall : most;
        }
    }
    *soonest = answered ? most : SASS_STALL_MAX_LEN;
    return SASS_SCHEDULE_FIXED;
}

unsigned int sass_pair_soonest(const SassMachine *machine, const char *writer, const char *reader)
{
    unsigned int most = 0u;
    int answered = 0;
    for (unsigned int at = 0u; at < machine->soonests; at += 1u)
    {
        const SassSoonest *const pair = &machine->soonest[at];
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = writer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = pair->operation, .ci = EMBED_FALSE) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = reader, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = pair->reader, .ci = EMBED_FALSE))
        {
            answered = 1;
            most = (pair->stall > most) ? pair->stall : most;
        }
    }
    return answered ? most : SASS_STALL_MAX_LEN;
}

int sass_late_answer_read(SassMachine *machine, const char *question, unsigned int answered)
{
    static const char s_head[] = "late ";
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = s_head, .ci = EMBED_FALSE))
    {
        return 0;
    }
    const char *const operation = &question[EMBED_SIZEOF(s_head) - 1u];
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operation,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
    if ((answered == 0u) || (length == 0u) || (length >= SASS_MACHINE_TOKEN) || (machine->lates == SASS_MACHINE_LATE))
    {
        return 1;
    }
    VerbaLinea late_line = mmgr_line_over(machine->late[machine->lates], SASS_MACHINE_TOKEN);
    mmgr_line_put_max(&late_line, operation, length);
    (void)mmgr_line_finish(&late_line);
    if (!schedule_answered_late(machine, machine->late[machine->lates]))
    {
        machine->lates += 1u;
    }
    return 1;
}
