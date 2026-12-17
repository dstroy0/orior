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
int msq_illegal_found(const char *text, size_t length)
{
    static const char s_illegal_marker[] = "Illegal instruction found";
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = length, .other = s_illegal_marker,
                      .other_len = sizeof(s_illegal_marker) - 1u) != NULL;
}

static void msq_register_add(MsqRegisters *set, unsigned long long number)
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
    for (size_t at =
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
        const size_t inside =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "]");
        const int descriptor =
            (at >= 4u) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = &raw[at - 4u],
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "desc", .ci = EMBED_FALSE);
        // each R of the bracket, reached from the one before it
        for (size_t place = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = inside, .other = "R");
             place < inside; place += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[place + 1u],
                                                      .cap = inside - place - 1u, .other = "R"))
        {
            const int uniform = (place > 0u) && (text[place - 1u] == 'U');
            const size_t start = uniform ? (place - 1u) : place;
            // Explicit cast reads the byte as its code point
            if (((start > 0u) && msq_word(text[start - 1u])) ||
                !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[place + 1u]))
            {
                continue;
            }
            const char *after = NULL;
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
void msq_addresses(const MsqListing *listing, size_t first, size_t end, MsqRegisters *set)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = sizeof(*set), .val = 0);
    for (size_t at = first; at < end; at += 1u)
    {
        if (msq_addresses_added(listing->lines[at].raw, set))
        {
            break;
        }
    }
}

// the widest a register the operation `operation` names reaches past itself: 3 for .128, 1 for .WIDE or .64, else 0
static unsigned int msq_widened(const char *operation, size_t length)
{
    char retained[96];
    const size_t copied = (length < (sizeof(retained) - 1u)) ? length : (sizeof(retained) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = retained, .src = operation, .bytes = copied);
    retained[copied] = '\0';
    return (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = retained, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = ".128", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL)
               ? 3u
               : (((EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = retained, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = ".WIDE", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .ci = EMBED_FALSE) != NULL) ||
                   (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = retained, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = ".64", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL))
                      ? 1u
                      : 0u);
}

// the length of the first word of `text`, its spaces before skipped into `*start`
size_t msq_first_word(const char *text, size_t *start)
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
    size_t start = 0u;
    const size_t operation = msq_first_word(body, &start);
    const unsigned int widened = msq_widened(body + start, operation);
    const char *const rest = body + start + operation;
    int found = 0;
    // each R, reached from the one before it
    for (size_t at = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = rest, .cap = PLATFORM_TEXT_TO_TERMINATOR,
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
        const char *after = NULL;
        const unsigned long long number =
            EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &rest[at + 1u], .end = &after);
        // Explicit cast reads the place past the number as an offset into the operands
        const size_t walk = (size_t)(after - rest);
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = sizeof(*set), .val = 0);
    size_t start = 0u;
    const size_t operation = msq_first_word(body, &start);
    const char *const rest = body + start + operation;
    size_t operand = 0u;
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
    const char *after = NULL;
    const unsigned long long number = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &first[1], .end = &after);
    // Explicit cast reads the place past the number as an offset into the operand
    const size_t walk = (size_t)(after - first);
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
    if (class_ == NULL)
    {
        msq_registers_written(body, set);
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = sizeof(*set), .val = 0);
    size_t start = 0u;
    const size_t operation = msq_first_word(body, &start);
    const unsigned int width = msq_widened(body + start, operation);
    for (size_t each = 0u; each < (sizeof(s_written) / sizeof(s_written[0])); each += 1u)
    {
        const TablesField *const field = tables_field_by_operand(class_, s_written[each].operand);
        const unsigned long long zero = s_written[each].zero;
        const unsigned long long number = (field != NULL) ? tables_field_read(field, low, high) : zero;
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
        const TablesField *const shown = (class_ != NULL) ? tables_field_by_operand(class_, "e_desc") : NULL;
        const int described = (shown != NULL) && (tables_field_read(shown, low, high) != 0ULL);
        for (size_t each = 0u; described && (each < (sizeof(s_descriptors) / sizeof(s_descriptors[0]))); each += 1u)
        {
            const TablesField *const field = tables_field_by_operand(class_, s_descriptors[each]);
            const unsigned long long number = (field != NULL) ? tables_field_read(field, low, high) : MSQ_UNIFORM_RZ;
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
    size_t start = 0u;
    const size_t operation = msq_first_word(body, &start);
    const char *const operands = body + start + operation;
    // each open bracket, reached from the one before it
    for (size_t at = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operands, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "[");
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

// The access of the operation `operation`, `length` bytes: 'L' for a load or 'S' for a store, and its space, the letter
// after `LD` or `ST`. The return is 0 where the operation is neither, or its third letter is not a capital that ends
// the name or comes before a `.`
static char msq_access_kind(const char *operation, size_t length, char *space)
{
    // Explicit cast reads the byte as its code point
    if ((length < 3u) || !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_UPPER, .byte = (embed_u8)operation[2]) ||
        ((length > 3u) && (operation[3] != '.')))
    {
        return '\0';
    }
    *space = operation[2];
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = operation, .cap = length, .other = "LD", .ci = EMBED_FALSE))
    {
        return 'L';
    }
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = operation, .cap = length, .other = "ST", .ci = EMBED_FALSE))
    {
        return 'S';
    }
    return '\0';
}

// the bytes that the access `operation`, `length` bytes, moves: 16 for .128, 8 for .64, 2 for .U16 or .S16, 1 for .U8
// or .S8, else 4
static unsigned long long msq_access_size(const char *operation, size_t length)
{
    // each part of an operation that names a size, and the bytes of that size
    static const struct
    {
        const char *part;
        unsigned long long bytes;
    } s_sizes[] = {{".128", 16ULL}, {".64", 8ULL}, {".U16", 2ULL}, {".S16", 2ULL}, {".U8", 1ULL}, {".S8", 1ULL}};
    for (size_t each = 0u; each < (sizeof(s_sizes) / sizeof(s_sizes[0])); each += 1u)
    {
        if (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = operation, .cap = length, .other = s_sizes[each].part,
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL)
        {
            return s_sizes[each].bytes;
        }
    }
    return 4ULL;
}

// The address bracket of the access `operands`: `[R<n>.64]`, `[R<n>.64+0x<hex>]` or `[R<n>.64+-0x<hex>]`, after a
// `desc[URn]` where the vendor prints one. The return is 1 with the register in `*number`, the offset in `*offset` and
// `*negative` set where it reads `+-`. It is 0 for any other form, and where a second `[` follows the bracket
static int msq_address_read(const char *operands, unsigned long long *number, unsigned long long *offset, int *negative)
{
    size_t at =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operands, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "[");
    if ((operands[at] != '\0') && (at >= 4u) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = &operands[at - 4u], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "desc", .ci = EMBED_FALSE))
    {
        at += 1u + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &operands[at + 1u],
                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "]");
        at += (operands[at] != '\0') ? 1u : 0u;
    }
    const char *const text = &operands[at];
    // Explicit cast reads the byte as its code point
    if ((text[0] != '[') || (text[1] != 'R') ||
        !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[2]))
    {
        return 0;
    }
    const char *after = NULL;
    *number = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &text[2], .end = &after);
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = after, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".64",
                    .ci = EMBED_FALSE))
    {
        return 0;
    }
    after += 3;
    *offset = 0ULL;
    *negative = 0;
    if (after[0] == '+')
    {
        *negative = (after[1] == '-');
        const char *const hex = after + 1 + *negative;
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = hex, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0x",
                        .ci = EMBED_FALSE))
        {
            return 0;
        }
        const char *end = NULL;
        *offset = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hex + 2, .end = &end, .base = 16u);
        if (end == hex + 2)
        {
            return 0;
        }
        after = end;
    }
    return (after[0] == ']') && (after[1 + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = after + 1,
                                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "[")] == '\0');
}

// The probe `body` of `question` as a load or store that stays inside the memory of its thread. The code before the
// probe is the lines of `listing` with an offset below the place of the probe. Each access with no guard and of the
// kind and space of the probe adds its address registers to a set. Its descriptor pair from its encoding goes in too.
// Each line then takes out of the set each register that it writes, read from its encoding in `tables`.
//
// The probe must read its address as `[R<n>.64]` with an offset of 0 or more. R<n>, R<n+1> and its descriptor pair
// must all be in the set. Its offset and size must stay inside the case of the thread for a load, or its record for a
// store. Its offset must be a multiple of its size. The return is 1 where all of this holds, else 0. A question with no
// sizes gets 0
int msq_access_bounded(const struct TablesSetTag *tables, const MsqQuestion *question, const MsqListing *listing,
                       const char *body)
{
    size_t start = 0u;
    const size_t operation = msq_first_word(body, &start);
    char space = '\0';
    const char kind = msq_access_kind(body + start, operation, &space);
    unsigned long long number = 0ULL;
    unsigned long long offset = 0ULL;
    int negative = 0;
    if ((kind == '\0') || !question->placed ||
        !msq_address_read(body + start + operation, &number, &offset, &negative) || negative)
    {
        return 0;
    }
    const unsigned long long bound = (kind == 'L') ? question->case_bytes : question->record_bytes;
    const unsigned long long size = msq_access_size(body + start, operation);
    // an access at an offset that is no multiple of its size faults on the part
    if ((offset > bound) || (size > (bound - offset)) || ((offset % size) != 0ULL))
    {
        return 0;
    }
    MsqRegisters set;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &set, .bytes = sizeof(set), .val = 0);
    const unsigned long long end = question->place * 16ULL;
    for (size_t at = 0u; (at < listing->count) && (listing->lines[at].offset < end); at += 1u)
    {
        const MsqLine *const line = &listing->lines[at];
        if ((line->offset + 16ULL) > question->code.size)
        {
            return 0;
        }
        const MsqBytes encoding = {question->code.bytes + line->offset, 16ULL};
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = encoding.bytes, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = encoding.bytes + 8u, .bytes = 8u);
        size_t line_start = 0u;
        const size_t line_operation = msq_first_word(line->body, &line_start);
        size_t raw_start = 0u;
        (void)msq_first_word(line->raw, &raw_start);
        char line_space = '\0';
        if ((line->raw[raw_start] != '@') &&
            (msq_access_kind(line->body + line_start, line_operation, &line_space) == kind) && (line_space == space))
        {
            (void)msq_addresses_added(line->raw, &set);
            msq_descriptors_encoded(tables, &encoding, &set);
        }
        MsqRegisters written;
        msq_registers_encoded(tables, low, high, line->body, &written);
        for (size_t word = 0u; word < (sizeof(set.bits) / sizeof(set.bits[0])); word += 1u)
        {
            set.bits[word] &= ~written.bits[word];
        }
    }
    MsqRegisters needed;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &needed, .bytes = sizeof(needed), .val = 0);
    msq_register_add(&needed, number);
    msq_register_add(&needed, number + 1ULL);
    const MsqBytes probe = {question->word, 16ULL};
    msq_descriptors_encoded(tables, &probe, &needed);
    for (size_t word = 0u; word < (sizeof(set.bits) / sizeof(set.bits[0])); word += 1u)
    {
        if ((needed.bits[word] & ~set.bits[word]) != 0ULL)
        {
            return 0;
        }
    }
    return 1;
}

// a run put in a set: its bytes, and its place in the order of the puts
typedef struct
{
    MsqBytes item;
    size_t order;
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
    // a run is at max a container's code, which a size_t counts
    const int bytes = (one->item.size == 0ULL)
                          ? 0
                          : EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->item.bytes, .other = other->item.bytes,
                                       .bytes = (size_t)one->item.size);
    if (bytes != 0)
    {
        return bytes;
    }
    return (one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0);
}

// the set made ready for as many as `max` puts: 1, or 0 where the system gives no memory
int msq_distinct_made(MsqDistinct *set, size_t max)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = sizeof(*set), .val = 0);
    set->items = (MsqBytes *)platform_cell_taken((max + 1u) * sizeof(MsqBytes), platform_place_g_program_owner, 0);
    set->put = (MsqBytes *)platform_cell_taken((max + 1u) * sizeof(MsqBytes), platform_place_g_program_owner, 0);
    set->index = (size_t **)platform_cell_taken((max + 1u) * sizeof(size_t *), platform_place_g_program_owner, 0);
    set->room = max;
    return (set->items != NULL) && (set->put != NULL) && (set->index != NULL);
}

// `item` put in the set. msq_distinct_sorted writes its index to `index`. A put past the room of the set is not kept,
// and the sort then refuses
void msq_distinct_put(MsqDistinct *set, const MsqBytes *item, size_t *index)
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
    const size_t count = set->put_count;
    if (count > set->room)
    {
        return 0;
    }
    if (count == 0u)
    {
        return 1;
    }
    MsqDistinctPut *const sorted = (MsqDistinctPut *)platform_cell_taken(
        count * sizeof(MsqDistinctPut), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqDistinctPut *const spare = (MsqDistinctPut *)platform_cell_taken(
        count * sizeof(MsqDistinctPut), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    size_t *const first =
        (size_t *)platform_cell_taken(count * sizeof(size_t), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int met = (sorted != NULL) && (spare != NULL) && (first != NULL);
    if (met)
    {
        for (size_t order = 0u; order < count; order += 1u)
        {
            sorted[order] = (MsqDistinctPut){set->put[order], order};
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = sorted, .bytes = sizeof(MsqDistinctPut), .scratch = spare,
                         .count = count, .order = msq_distinct_order);
        // each put names the first put of its run, the least in the order since the order breaks ties
        size_t lead = sorted[0].order;
        for (size_t at = 0u; at < count; at += 1u)
        {
            const int same =
                (at != 0u) && (sorted[at].item.size == sorted[at - 1u].item.size) &&
                ((sorted[at].item.size == 0ULL) ||
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = sorted[at].item.bytes, .other = sorted[at - 1u].item.bytes,
                             .bytes = (size_t)sorted[at].item.size) == 0));
            lead = same ? lead : sorted[at].order;
            first[sorted[at].order] = lead;
        }
        // The orders run from 0 to count. A first put takes the next index as the walk meets it, and every later put
        // of its run takes that index after it
        for (size_t order = 0u; order < count; order += 1u)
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = sizeof(*set), .val = 0);
}
