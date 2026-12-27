// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kernel_read.c: what the query reads of one kernel of the stick. Whether the vendor read an illegal instruction, and
// each register that the lines of the kernel reach and write. Also the code of the container, and the distinct readings
// of a run, each once.
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

#include "../tables/read.h"

// 1 where the output of a read reports that it found an illegal instruction
int msq_illegal_found(const char *text, embed_word length)
{
    static const char s_illegal_marker[] = "Illegal instruction found";
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = length, .other = s_illegal_marker,
                      .other_len = EMBED_SIZEOF(s_illegal_marker) - 1u) != EMBED_NULL;
}

// the register `number` added to `set`. A number past the set adds nothing
void msq_register_add(MsqRegisters *set, unsigned long long number)
{
    if (number < MSQ_REGISTERS)
    {
        set->bits[number / 64u] |= 1ULL << (number % 64u);
    }
}

// The registers that the line `raw` reads an address from, added to `set`. Each is an `R<number>` or a `UR<number>`
// with the edge of a word before it, inside a `[` that opens no constant bank. Then the register after it, where it
// reads `.64`. RZ and URZ are no register. A bank opens with the word `c` or `C`, and its second `[` comes after its
// first `]`.
//
// A descriptor such as `desc[UR4]` opens no bank. It names a uniform pair, UR4 and UR5, and the `[` after its `]`
// holds the address. A uniform register goes into `set` at MSQ_UNIFORM_FIRST past its number. The return is 1 where
// the line is an EXIT with no guard, the end of what the call reads
int msq_addresses_added(const char *raw, MsqRegisters *set)
{
    // 1 where the bracket before this one opened a constant bank
    int bank = 0;
    // each open bracket, reached from the one before it
    for (embed_word at =
             EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = raw, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "[");
         raw[at] != '\0'; at += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &raw[at + 1u],
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "["))
    {
        const int second = (at > 0u) && (raw[at - 1u] == ']');
        const int opens_bank = !second && (at > 0u) && ((raw[at - 1u] == 'c') || (raw[at - 1u] == 'C')) &&
                               ((at == 1u) || !msq_word(raw[at - 2u]));
        const int skipped = opens_bank || (second && bank);
        bank = opens_bank;
        if (skipped)
        {
            continue;
        }
        // the text of the bracket, to its `]` or to the end of the line
        const char *const text = &raw[at + 1u];
        const embed_word inside =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "]");
        const int descriptor =
            (at >= 4u) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = &raw[at - 4u],
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "desc", .ci = EMBED_FALSE);
        // each R of the bracket, reached from the one before it
        for (embed_word place = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = inside, .other = "R");
             place < inside; place += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[place + 1u],
                                                      .cap = inside - place - 1u, .other = "R"))
        {
            const int uniform = (place > 0u) && (text[place - 1u] == 'U');
            const embed_word start = uniform ? (place - 1u) : place;
            // Explicit cast reads the byte as its code point
            if (((start > 0u) && msq_word(text[start - 1u])) ||
                !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[place + 1u]))
            {
                continue;
            }
            const char *after = EMBED_NULL;
            const unsigned long long number =
                EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &text[place + 1u], .end = &after);
            const unsigned long long first = uniform ? MSQ_UNIFORM_FIRST : 0ULL;
            msq_register_add(set, first + number);
            if ((uniform && descriptor) ||
                EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = after, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = ".64", .ci = EMBED_FALSE))
            {
                msq_register_add(set, first + number + 1ULL);
            }
        }
    }
    return (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = raw, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "EXIT",
                       .ci = EMBED_FALSE)) &&
           !msq_word(raw[4]);
}

// every register the lines `first` to `end` of `listing` read an address from, to the first EXIT with no guard
void msq_addresses(const MsqListing *listing, embed_word first, embed_word end, MsqRegisters *set)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
    for (embed_word at = first; at < end; at += 1u)
    {
        if (msq_addresses_added(listing->lines[at].raw, set))
        {
            break;
        }
    }
}

// the widest a register the operation `operation` names reaches past itself: 3 for .128, 1 for .WIDE or .64, else 0
static unsigned int msq_widened(const char *operation, embed_word length)
{
    char retained[96];
    const embed_word copied = (length < (EMBED_SIZEOF(retained) - 1u)) ? length : (EMBED_SIZEOF(retained) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = retained, .src = operation, .bytes = copied);
    retained[copied] = '\0';
    return (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = retained, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = ".128", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL)
               ? 3u
               : (((EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = retained, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = ".WIDE", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) != EMBED_NULL) ||
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = retained, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = ".64", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) != EMBED_NULL))
                      ? 1u
                      : 0u);
}

// the length of the first word of `text`, its spaces before skipped into `*start`
embed_word msq_first_word(const char *text, embed_word *start)
{
    *start =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = MSQ_SPACES);
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[*start], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = MSQ_SPACES);
}

// The highest register that the instruction `body` reaches at or past `registers`, the count that its kernel allots.
// A pair reaches the register after the one named, and a quad the third after it. Every register of an operation
// read `.WIDE`, `.64` or `.128` does so too. Each `R<number>` with the edge of a word before it and after it, past the
// operation, is a register. The return is 1 with `*reached` set. It is 0 where every register that it reaches lies
// below the count, or the caller gives no count
int msq_register_reached(const char *body, unsigned int registers, unsigned long long *reached)
{
    if (registers == 0u)
    {
        return 0;
    }
    embed_word start = 0u;
    const embed_word operation = msq_first_word(body, &start);
    const unsigned int widened = msq_widened(body + start, operation);
    const char *const rest = body + start + operation;
    int found = 0;
    // each R, reached from the one before it
    for (embed_word at = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "R");
         rest[at] != '\0'; at += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &rest[at + 1u],
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "R"))
    {
        // the start of what follows the operation is a word's edge, as is any place after a character no word contains.
        // Explicit cast reads the byte as its code point
        if (((at > 0u) && msq_word(rest[at - 1u])) ||
            !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)rest[at + 1u]))
        {
            continue;
        }
        const char *after = EMBED_NULL;
        const unsigned long long number =
            EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &rest[at + 1u], .end = &after);
        // Explicit cast reads the place past the number as an offset into the operands
        const embed_word walk = (embed_word)(after - rest);
        // the width the operand names where `.64` or `.128` follows it and a word's edge after that, else the
        // operation's
        unsigned int width = widened;
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = rest + walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = ".128", .ci = EMBED_FALSE)) &&
            !msq_word(rest[walk + 4u]))
        {
            width = 3u;
        }
        else if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = rest + walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = ".64", .ci = EMBED_FALSE)) &&
                 !msq_word(rest[walk + 3u]))
        {
            width = 1u;
        }
        else if (msq_word(rest[walk]))
        {
            continue;
        }
        const unsigned long long reaching = number + width;
        if ((reaching >= registers) && (!found || (reaching > *reached)))
        {
            *reached = reaching;
            found = 1;
        }
    }
    return found;
}

// the general registers that the instruction `body` writes: its first operand where that is one, `R<number>` and the
// edge of a word. Then the rest of a pair or a quad, where the operation reads `.WIDE`, `.64` or `.128`
void msq_registers_written(const char *body, MsqRegisters *set)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
    embed_word start = 0u;
    const embed_word operation = msq_first_word(body, &start);
    const char *const rest = body + start + operation;
    embed_word operand = 0u;
    if (msq_first_word(rest, &operand) == 0u)
    {
        return;
    }
    const char *const first = rest + operand;
    // Explicit cast reads the byte as its code point
    if ((first[0] != 'R') || !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)first[1]))
    {
        return;
    }
    const char *after = EMBED_NULL;
    const unsigned long long number = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &first[1], .end = &after);
    // Explicit cast reads the place past the number as an offset into the operand
    const embed_word walk = (embed_word)(after - first);
    if (msq_word(first[walk]))
    {
        return;
    }
    const unsigned int width = msq_widened(body + start, operation);
    for (unsigned int place = 0u; place <= width; place += 1u)
    {
        msq_register_add(set, number + place);
    }
}

// The registers that the instruction `low`, `high` writes, into `set`, which the call clears first. The class of the
// instruction in `tables` names each operand that gets a register written, Rd, Rd2 and URd. Each field gives its
// register. RZ and URZ are no register.
//
// A uniform register goes into `set` at MSQ_UNIFORM_FIRST past its number. The operation in `body` gives the width, as
// msq_registers_written reads it. Where the tables know no class of the instruction, the call reads `body` as
// msq_registers_written does
void msq_registers_encoded(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high,
                           const char *body, MsqRegisters *set)
{
    // each operand that names a written register, the value of its field that names no register, and the place of its
    // register 0 in `set`
    static const struct
    {
        const char *operand;
        unsigned long long zero;
        unsigned long long first;
    } s_written[] = {
        {"Rd", MSQ_REGISTER_RZ, 0ULL}, {"Rd2", MSQ_REGISTER_RZ, 0ULL}, {"URd", MSQ_UNIFORM_RZ, MSQ_UNIFORM_FIRST}};
    const TablesClass *const class_ = tables_class_of(tables, low, high);
    if (class_ == EMBED_NULL)
    {
        msq_registers_written(body, set);
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
    embed_word start = 0u;
    const embed_word operation = msq_first_word(body, &start);
    const unsigned int width = msq_widened(body + start, operation);
    for (embed_word each = 0u; each < (EMBED_SIZEOF(s_written) / EMBED_SIZEOF(s_written[0])); each += 1u)
    {
        const TablesField *const field = tables_field_by_operand(class_, s_written[each].operand);
        const unsigned long long zero = s_written[each].zero;
        const unsigned long long number = (field != EMBED_NULL) ? tables_field_read(field, low, high) : zero;
        for (unsigned int place = 0u; (number != zero) && (place <= width); place += 1u)
        {
            msq_register_add(set, s_written[each].first + number + place);
        }
    }
}

// The memory descriptors that the instructions of `piece` read, added to `set`. A global access reads its descriptor
// from a pair of uniform registers that the field Ra_URb, Ra_URc or Ra_URd of its class names. It does this only where
// the operand e_desc of its class is on, as the vendor prints the pair as `desc[URn]` only there. The compiler writes
// values in the field where e_desc is off, and its code runs with no instruction that sets them. The call adds the
// pair at MSQ_UNIFORM_FIRST past its number.
//
// URZ is no register. An encoding that the tables know no class of, or with e_desc off or absent, adds nothing
void msq_descriptors_encoded(const struct TablesSetTag *tables, const MsqBytes *piece, MsqRegisters *set)
{
    // each operand that names the uniform register pair of a memory descriptor
    static const char *const s_descriptors[] = {"Ra_URb", "Ra_URc", "Ra_URd"};
    for (unsigned long long at = 0ULL; (at + 16ULL) <= piece->size; at += 16ULL)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = piece->bytes + at, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = piece->bytes + at + 8u, .bytes = 8u);
        const TablesClass *const class_ = tables_class_of(tables, low, high);
        const TablesField *const shown =
            (class_ != EMBED_NULL) ? tables_field_by_operand(class_, "e_desc") : EMBED_NULL;
        const int described = (shown != EMBED_NULL) && (tables_field_read(shown, low, high) != 0ULL);
        for (embed_word each = 0u; described && (each < (EMBED_SIZEOF(s_descriptors) / EMBED_SIZEOF(s_descriptors[0])));
             each += 1u)
        {
            const TablesField *const field = tables_field_by_operand(class_, s_descriptors[each]);
            const unsigned long long number =
                (field != EMBED_NULL) ? tables_field_read(field, low, high) : MSQ_UNIFORM_RZ;
            if (number != MSQ_UNIFORM_RZ)
            {
                msq_register_add(set, MSQ_UNIFORM_FIRST + number);
                msq_register_add(set, MSQ_UNIFORM_FIRST + number + 1ULL);
            }
        }
    }
}

// 1 where the operands of `body`, the text past its first word, contain a memory operand: a `[` not after `]`, `c` or
// `C`
int msq_memory(const char *body)
{
    embed_word start = 0u;
    const embed_word operation = msq_first_word(body, &start);
    const char *const operands = body + start + operation;
    // each open bracket, reached from the one before it
    for (embed_word at = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operands,
                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "[");
         operands[at] != '\0'; at += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &operands[at + 1u],
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "["))
    {
        if ((at == 0u) || ((operands[at - 1u] != ']') && (operands[at - 1u] != 'c') && (operands[at - 1u] != 'C')))
        {
            return 1;
        }
    }
    return 0;
}

// a run put in a set: its bytes, and its place in the order of the puts
typedef struct
{
    MsqBytes item;
    embed_word order;
} MsqDistinctPut;

// the order of two puts: by their size, then by their bytes, then by the order of the puts
static int msq_distinct_order(const void *left, const void *right)
{
    const MsqDistinctPut *const one = (const MsqDistinctPut *)left;
    const MsqDistinctPut *const other = (const MsqDistinctPut *)right;
    if (one->item.size != other->item.size)
    {
        return (one->item.size < other->item.size) ? -1 : 1;
    }
    // a run is at max a container's code, which an embed_word counts
    const embed_iword bytes = (one->item.size == 0ULL)
                                  ? 0L
                                  : EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->item.bytes,
                                               .other = other->item.bytes, .bytes = (embed_word)one->item.size);
    if (bytes != 0L)
    {
        return (bytes < 0L) ? -1 : 1;
    }
    return (one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0);
}

// the set made ready for as many as `max` puts: 1, or 0 where the system gives no memory
int msq_distinct_made(MsqDistinct *set, embed_word max)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
    // the query gives the set back before its call returns: cells of the temporary tier
    set->items = (MsqBytes *)platform_cell_taken((max + 1u) * EMBED_SIZEOF(MsqBytes), platform_place_g_program_owner,
                                                 PLATFORM_TIER_TEMPORARY);
    set->put = (MsqBytes *)platform_cell_taken((max + 1u) * EMBED_SIZEOF(MsqBytes), platform_place_g_program_owner,
                                               PLATFORM_TIER_TEMPORARY);
    set->index = (embed_word **)platform_cell_taken((max + 1u) * EMBED_SIZEOF(embed_word *),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    set->room = max;
    return (set->items != EMBED_NULL) && (set->put != EMBED_NULL) && (set->index != EMBED_NULL);
}

// `item` put in the set. msq_distinct_sorted writes its index to `index`. A put past the room of the set is not kept,
// and the sort then refuses
void msq_distinct_put(MsqDistinct *set, const MsqBytes *item, embed_word *index)
{
    if (set->put_count < set->room)
    {
        set->put[set->put_count] = *item;
        set->index[set->put_count] = index;
    }
    set->put_count += 1u;
}

// The puts of the set, sorted once by their bytes. Each run of equal puts is one distinct item, and the first put of
// it gives its place. The items go in the order of their first puts, and each put gets the index of its item. The
// return is 1. It is 0 where the puts passed the room of the set, or the system gives no memory
int msq_distinct_sorted(MsqDistinct *set)
{
    const embed_word count = set->put_count;
    if (count > set->room)
    {
        return 0;
    }
    if (count == 0u)
    {
        return 1;
    }
    MsqDistinctPut *const sorted = (MsqDistinctPut *)platform_cell_taken(
        count * EMBED_SIZEOF(MsqDistinctPut), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqDistinctPut *const spare = (MsqDistinctPut *)platform_cell_taken(
        count * EMBED_SIZEOF(MsqDistinctPut), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word *const first = (embed_word *)platform_cell_taken(
        count * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int met = (sorted != EMBED_NULL) && (spare != EMBED_NULL) && (first != EMBED_NULL);
    if (met)
    {
        for (embed_word order = 0u; order < count; order += 1u)
        {
            sorted[order] = (MsqDistinctPut){set->put[order], order};
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = sorted, .bytes = EMBED_SIZEOF(MsqDistinctPut), .scratch = spare,
                         .count = count, .order = msq_distinct_order);
        // each put names the first put of its run, the least in the order since the order breaks ties
        embed_word lead = sorted[0].order;
        for (embed_word at = 0u; at < count; at += 1u)
        {
            const int same =
                (at != 0u) && (sorted[at].item.size == sorted[at - 1u].item.size) &&
                ((sorted[at].item.size == 0ULL) ||
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = sorted[at].item.bytes, .other = sorted[at - 1u].item.bytes,
                             .bytes = (embed_word)sorted[at].item.size) == 0));
            lead = same ? lead : sorted[at].order;
            first[sorted[at].order] = lead;
        }
        // The orders run from 0 to count. A first put takes the next index as the walk meets it, and every later put
        // of its run takes that index after it
        for (embed_word order = 0u; order < count; order += 1u)
        {
            if (first[order] == order)
            {
                set->items[set->count] = set->put[order];
                *set->index[order] = set->count;
                set->count += 1u;
            }
            else
            {
                *set->index[order] = *set->index[first[order]];
            }
        }
    }
    platform_cell_released(first, platform_place_g_program_owner);
    platform_cell_released(spare, platform_place_g_program_owner);
    platform_cell_released(sorted, platform_place_g_program_owner);
    return met;
}

void msq_distinct_free(MsqDistinct *set)
{
    platform_cell_released(set->index, platform_place_g_program_owner);
    platform_cell_released(set->put, platform_place_g_program_owner);
    platform_cell_released(set->items, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
}
