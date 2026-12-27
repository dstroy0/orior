// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// composed.c: the places that the teacher composes past the probe of a question. The cross refuses a control
// transfer among them, a memory access outside the memory of the question, and a write to an address register.
#include "../../../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

// The registers that the code of `question` after its composed places reads an address from, into `set`. These are
// the lines of `listing` from the end of the composed places to the first EXIT with no guard
void msq_composed_after(const MsqQuestion *question, const MsqListing *listing, MsqRegisters *set)
{
    const unsigned long long end = (question->place + question->composed_places) * 16ULL;
    embed_word first = 0u;
    while ((first < listing->count) && (listing->lines[first].offset < end))
    {
        first += 1u;
    }
    msq_addresses(listing, first, listing->count, set);
}

// The reason that the composed places of `question` past its probe refuse, into `why` of `room` bytes, empty where they
// pass. The probe is `probe`, and `listing` is the frame of the question. Each composed place must be in the code. It
// must be no control transfer, and its memory access must stay in the memory of the question (msq_access_bounded). It
// must write no address register of the code after the composed places. The byte of the place that refuses goes into
// `*refused_at`, or 0 where none refuses
void msq_composed_read(const struct TablesSetTag *tables, const MsqQuestion *question, const MsqListing *listing,
                       const char *probe, char *why, embed_word room, unsigned long long *refused_at)
{
    VerbaLinea why_line = mmgr_line_over(why, room);
    *refused_at = 0ULL;
    const unsigned long long first = (question->place + 1ULL) * 16ULL;
    const unsigned long long end = (question->place + question->composed_places) * 16ULL;
    if (question->composed_places <= 1u)
    {
        (void)mmgr_line_finish(&why_line);
        return;
    }
    if (end > question->code.size)
    {
        mmgr_line_put(&why_line, "the composed places pass the end of the code");
        (void)mmgr_line_finish(&why_line);
        return;
    }
    MsqRegisters after;
    msq_composed_after(question, listing, &after);
    for (embed_word place = 0u; (why_line.at == 0ULL) && (place < listing->count); place += 1u)
    {
        const MsqLine *const line = &listing->lines[place];
        if ((line->offset < first) || (line->offset >= end))
        {
            continue;
        }
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = question->code.bytes + line->offset, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = question->code.bytes + line->offset + 8u, .bytes = 8u);
        MsqRegisters written;
        msq_registers_encoded(tables, low, high, line->body, &written);
        long long overwritten = -1;
        for (unsigned int number = 0u; (overwritten < 0) && (number < MSQ_REGISTERS); number += 1u)
        {
            overwritten = ((written.bits[number / 64u] & after.bits[number / 64u] & (1ULL << (number % 64u))) != 0ULL)
                              ? (long long)number
                              : overwritten;
        }
        if (msq_control_read(line->body))
        {
            mmgr_line_put(&why_line, "the vendor reads a control transfer at byte ");
            mmgr_line_decimal(&why_line, line->offset, 1u);
            mmgr_line_put(&why_line, " of the composed code");
        }
        else if (msq_memory(line->body) &&
                 !msq_access_bounded(tables, question, listing, probe, line->offset, line->body))
        {
            mmgr_line_put(&why_line, "the vendor reads a memory access at byte ");
            mmgr_line_decimal(&why_line, line->offset, 1u);
            mmgr_line_put(&why_line, " of the composed code, outside the memory the question gives");
        }
        else if (overwritten >= 0)
        {
            // a uniform register stands at MSQ_UNIFORM_FIRST past its number in the set
            const int uniform = overwritten >= (long long)MSQ_UNIFORM_FIRST;
            mmgr_line_put(&why_line, uniform ? "the composed code writes UR" : "the composed code writes R");
            mmgr_line_decimal_signed(&why_line, uniform ? (overwritten - (long long)MSQ_UNIFORM_FIRST) : overwritten);
            mmgr_line_put(&why_line, " at byte ");
            mmgr_line_decimal(&why_line, line->offset, 1u);
            mmgr_line_put(&why_line, ", a register the code after it addresses memory through");
        }
        *refused_at = (why_line.at != 0ULL) ? line->offset : 0ULL;
    }
    (void)mmgr_line_finish(&why_line);
}
