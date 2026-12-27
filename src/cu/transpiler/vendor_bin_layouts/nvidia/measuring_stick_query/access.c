// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// access.c: the memory accesses of a question that the cross admits. A load stays in the case of its thread, and a
// store in its record. An access through the shared region stays in the bytes of the region.
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

// The access of the operation `operation`, `length` bytes: 'L' for a load or 'S' for a store, and its space, the letter
// after `LD` or `ST`. The return is 0 where the operation is neither, or its third letter is not a capital that ends
// the name or comes before a `.`
static char msq_access_kind(const char *operation, embed_word length, char *space)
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
static unsigned long long msq_access_size(const char *operation, embed_word length)
{
    // each part of an operation that names a size, and the bytes of that size
    static const struct
    {
        const char *part;
        unsigned long long bytes;
    } s_sizes[] = {{".128", 16ULL}, {".64", 8ULL}, {".U16", 2ULL}, {".S16", 2ULL}, {".U8", 1ULL}, {".S8", 1ULL}};
    for (embed_word each = 0u; each < (EMBED_SIZEOF(s_sizes) / EMBED_SIZEOF(s_sizes[0])); each += 1u)
    {
        if (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = operation, .cap = length, .other = s_sizes[each].part,
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL)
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
    embed_word at =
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
    const char *after = EMBED_NULL;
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
        const char *end = EMBED_NULL;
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

// the most that the cross gives as the alignment of a value: the alignment of 0, and a cap on a product of two
#define MSQ_ALIGN_MOST (1ULL << 20u)

// the general registers whose values the cross follows, R0 to R254 and the register after the widest pair
#define MSQ_VALUED (MSQ_ALLOTTED_MAX + 1u)

// the place of the shared region's address in the parameter bank, the fourth parameter (run_channel.h)
static const char s_shared_place[] = "c[0x0][0x178]";

// What the cross knows of a general register before an access. It knows nothing, or a range of words, or the low word
// of the shared region's address with a range of offsets past the region. Last is the high word of that address
typedef enum
{
    MSQ_VALUE_UNKNOWN = 0,
    MSQ_VALUE_RANGE = 1,
    MSQ_VALUE_SHARED = 2,
    MSQ_VALUE_SHARED_HIGH = 3
} MsqValueKind;

// A value: its kind, and its least and greatest. For the shared address these are the offsets past the region. Then
// the greatest power of two that divides each value of the range. The high word of the shared address keeps the
// register of its low word in `low`
typedef struct
{
    MsqValueKind kind;
    unsigned long long low;
    unsigned long long high;
    unsigned long long align;
} MsqValue;

// the alignment of the constant `value`: its lowest bit that is on, or MSQ_ALIGN_MOST for 0 and past it
static unsigned long long msq_align_of(unsigned long long value)
{
    const unsigned long long lowest = value & (~value + 1ULL);
    return ((value == 0ULL) || (lowest > MSQ_ALIGN_MOST)) ? MSQ_ALIGN_MOST : lowest;
}

// The operand `index` of `body`, the text past its operation, into `operand` of `room` bytes. The operands part at
// each comma and end at the semicolon, and an operand holds no space. The return is 1, or 0 where the body has no
// such operand, or the operand does not fit
static int msq_operand_read(const char *body, unsigned int index, char *operand, embed_word room)
{
    embed_word start = 0u;
    const embed_word operation = msq_first_word(body, &start);
    const char *at = body + start + operation;
    for (unsigned int each = 0u; each <= index; each += 1u)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",; ");
        if ((length == 0u) || (length >= room))
        {
            return 0;
        }
        if (each == index)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = operand, .src = at, .bytes = length);
            operand[length] = '\0';
            return 1;
        }
        at +=
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",;");
        if (at[0] != ',')
        {
            return 0;
        }
        at += 1;
    }
    return 0;
}

// The general register that `operand` names, `R<number>` with no part after it but `.reuse`, into `*number`. The
// return is 1, or 0 for RZ, for any other operand, and for a register past the ones the cross follows
static int msq_register_named(const char *operand, unsigned long long *number)
{
    // Explicit cast reads the byte as its code point
    if ((operand[0] != 'R') || !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)operand[1]))
    {
        return 0;
    }
    const char *after = EMBED_NULL;
    *number = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &operand[1], .end = &after);
    return ((after[0] == '\0') ||
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = after, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".reuse",
                       .ci = EMBED_FALSE)) &&
           (*number < MSQ_VALUED);
}

// The value of the operand `operand` that a line reads, from `values`. RZ reads 0. A register reads its value, and an
// immediate `0x<hex>` reads itself. Any other operand reads as unknown
static MsqValue msq_value_read(const MsqValue *values, const char *operand)
{
    MsqValue value = {MSQ_VALUE_UNKNOWN, 0ULL, 0ULL, 0ULL};
    unsigned long long number = 0ULL;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "RZ",
                   .ci = EMBED_FALSE))
    {
        value = (MsqValue){MSQ_VALUE_RANGE, 0ULL, 0ULL, MSQ_ALIGN_MOST};
    }
    else if (msq_register_named(operand, &number))
    {
        value = values[number];
    }
    else if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "0x", .ci = EMBED_FALSE))
    {
        const char *end = EMBED_NULL;
        const unsigned long long constant =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = operand + 2, .end = &end, .base = 16u);
        value = ((end != operand + 2) && (end[0] == '\0'))
                    ? (MsqValue){MSQ_VALUE_RANGE, constant, constant, msq_align_of(constant)}
                    : value;
    }
    return value;
}

// the range of 0 to `count` less 1, the index of a thread or a block in a launch of `count`, or unknown for no count
static MsqValue msq_index_range(unsigned int count)
{
    return (count == 0u) ? (MsqValue){MSQ_VALUE_UNKNOWN, 0ULL, 0ULL, 0ULL}
                         : (MsqValue){MSQ_VALUE_RANGE, 0ULL, (unsigned long long)count - 1ULL,
                                      (count == 1u) ? MSQ_ALIGN_MOST : 1ULL};
}

// The values that the unguarded line `body` gives, read from `values` before the line, into `given`, and the register
// of the first into `*to`. The return is the count of registers that it gives. It is 0 where the cross knows no value
// of the line, 1 for a word, or 2 for the shared address in a pair. The lines that give a value are these:
//
// - `S2R` of SR_CTAID.X or SR_TID.X gives the index of a block or a thread, by the launch's shape in `question`.
// - `MOV` gives its operand. `IADD3` gives the sum of its three, where each sum lies from 0 to the greatest word. An
//   operand with `-` before it takes its value away.
// - `LDC.64` of c[0x0][0x178] gives the shared address, 0 past the region.
// - `IMAD.WIDE.U32` of two ranges and the shared address gives the shared address, their product past it.
static unsigned int msq_values_given(const MsqQuestion *question, const MsqValue *values, const char *body,
                                     unsigned long long *to, MsqValue given[2])
{
    embed_word start = 0u;
    const embed_word length = msq_first_word(body, &start);
    char operation[48];
    char operand[4][48];
    if ((length >= EMBED_SIZEOF(operation)) || !msq_operand_read(body, 0u, operand[0], EMBED_SIZEOF(operand[0])) ||
        !msq_register_named(operand[0], to) || ((*to + 1ULL) >= MSQ_VALUED))
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = operation, .src = body + start, .bytes = length);
    operation[length] = '\0';
    unsigned int operands = 1u;
    while ((operands < 4u) && msq_operand_read(body, operands, operand[operands], EMBED_SIZEOF(operand[operands])))
    {
        operands += 1u;
    }
    const MsqValue unknown = {MSQ_VALUE_UNKNOWN, 0ULL, 0ULL, 0ULL};
    given[0] = unknown;
    given[1] = unknown;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = EMBED_SIZEOF(operation), .other = "S2R",
                   .ci = EMBED_FALSE) &&
        (operands == 2u))
    {
        const int block = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand[1], .cap = EMBED_SIZEOF(operand[1]),
                                     .other = "SR_CTAID.X", .ci = EMBED_FALSE);
        const int thread = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand[1], .cap = EMBED_SIZEOF(operand[1]),
                                      .other = "SR_TID.X", .ci = EMBED_FALSE);
        given[0] = block ? msq_index_range(question->blocks) : (thread ? msq_index_range(question->threads) : unknown);
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = EMBED_SIZEOF(operation), .other = "MOV",
                        .ci = EMBED_FALSE) &&
             (operands == 2u))
    {
        const MsqValue value = msq_value_read(values, operand[1]);
        given[0] = (value.kind == MSQ_VALUE_RANGE) ? value : unknown;
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = EMBED_SIZEOF(operation), .other = "IADD3",
                        .ci = EMBED_FALSE) &&
             (operands == 4u))
    {
        // the least and the greatest sum, signed, as an operand with `-` before it takes its range away
        long long least = 0;
        long long most = 0;
        MsqValue sum = {MSQ_VALUE_RANGE, 0ULL, 0ULL, MSQ_ALIGN_MOST};
        for (unsigned int each = 1u; each < 4u; each += 1u)
        {
            const int negative = (operand[each][0] == '-');
            const MsqValue value = msq_value_read(values, operand[each] + (negative ? 1 : 0));
            const int word = (value.kind == MSQ_VALUE_RANGE) && (value.high <= 0xffffffffULL);
            sum.kind = word ? sum.kind : MSQ_VALUE_UNKNOWN;
            // Explicit cast: a word goes into a signed 64-bit value whole
            least += word ? (negative ? -(long long)value.high : (long long)value.low) : 0;
            most += word ? (negative ? -(long long)value.low : (long long)value.high) : 0;
            sum.align = (value.align < sum.align) ? value.align : sum.align;
        }
        // The sum of three words passes no 64 bits. The part keeps the low word of the sum. That word is the sum where
        // the whole range lies from 0 to the greatest word
        const int inside = (least >= 0) && (most <= 0xffffffffLL);
        // Explicit cast: each end lies from 0 to the greatest word
        sum.low = inside ? (unsigned long long)least : 0ULL;
        sum.high = inside ? (unsigned long long)most : 0ULL;
        given[0] = inside ? sum : unknown;
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = EMBED_SIZEOF(operation), .other = "LDC.64",
                        .ci = EMBED_FALSE) &&
             (operands == 2u) &&
             EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand[1], .cap = EMBED_SIZEOF(operand[1]),
                        .other = s_shared_place, .ci = EMBED_FALSE))
    {
        given[0] = (MsqValue){MSQ_VALUE_SHARED, 0ULL, 0ULL, MSQ_ALIGN_MOST};
        given[1] = (MsqValue){MSQ_VALUE_SHARED_HIGH, *to, *to, 0ULL};
        return 2u;
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = EMBED_SIZEOF(operation),
                        .other = "IMAD.WIDE.U32", .ci = EMBED_FALSE) &&
             (operands == 4u))
    {
        const MsqValue left = msq_value_read(values, operand[1]);
        const MsqValue right = msq_value_read(values, operand[2]);
        unsigned long long added = 0ULL;
        const int shared = msq_register_named(operand[3], &added) && ((added + 1ULL) < MSQ_VALUED) &&
                           (values[added].kind == MSQ_VALUE_SHARED) &&
                           (values[added + 1ULL].kind == MSQ_VALUE_SHARED_HIGH) && (values[added + 1ULL].low == added);
        // each range is at max a word, and their product passes no 64 bits
        if (shared && (left.kind == MSQ_VALUE_RANGE) && (right.kind == MSQ_VALUE_RANGE) &&
            (left.high <= 0xffffffffULL) && (right.high <= 0xffffffffULL))
        {
            const unsigned long long product_align =
                ((left.align * right.align) > MSQ_ALIGN_MOST) ? MSQ_ALIGN_MOST : (left.align * right.align);
            const MsqValue base = values[added];
            given[0] =
                (MsqValue){MSQ_VALUE_SHARED, base.low + (left.low * right.low), base.high + (left.high * right.high),
                           (base.align < product_align) ? base.align : product_align};
            given[1] = (MsqValue){MSQ_VALUE_SHARED_HIGH, *to, *to, 0ULL};
            return 2u;
        }
    }
    return (given[0].kind == MSQ_VALUE_UNKNOWN) ? 0u : 1u;
}

// 1 where every register of `needed` is in `set`
static int msq_registers_held(const MsqRegisters *needed, const MsqRegisters *set)
{
    int held = 1;
    for (embed_word word = 0u; word < (EMBED_SIZEOF(set->bits) / EMBED_SIZEOF(set->bits[0])); word += 1u)
    {
        held = held && ((needed->bits[word] & ~set->bits[word]) == 0ULL);
    }
    return held;
}

// The access `body` at the byte `at` of the code of `question`, as a load or store that stays inside the memory that
// the question gives. The code before the access is the lines of `listing` with an offset below `at`. The listing
// prints a NOP at the place of the probe, and the call reads the probe `probe` and the question's word there.
//
// The access must read its address as `[R<n>.64]` with an offset of 0 or more, at a multiple of its size. It passes
// where it stays inside the case of the thread for a load, or its record for a store. Take each earlier access with no
// guard, of the same kind and space. It adds its address registers to a set, and its descriptor pair from its encoding.
// Each line then takes out of the set each register that it writes, read from its encoding in `tables`. R<n>, R<n+1>
// and the descriptor pair of the access must all be in the set.
//
// A global access also passes where it stays inside the shared region of the question. The call follows the value of
// each general register through the lines with no guard (msq_values_given). R<n> and R<n+1> must hold the shared
// address, and each offset past the region must keep the access inside the shared bytes. The alignment of the offsets
// must be a multiple of the size. An earlier global access with no guard must read the descriptor pair of the access.
//
// The return is 1 where the access passes, else 0. A question with no sizes gets 0
int msq_access_bounded(const struct TablesSetTag *tables, const MsqQuestion *question, const MsqListing *listing,
                       const char *probe, unsigned long long at, const char *body)
{
    embed_word start = 0u;
    const embed_word operation = msq_first_word(body, &start);
    char space = '\0';
    const char kind = msq_access_kind(body + start, operation, &space);
    unsigned long long number = 0ULL;
    unsigned long long offset = 0ULL;
    int negative = 0;
    const unsigned long long probe_at = question->place * 16ULL;
    if ((kind == '\0') || !question->placed ||
        !msq_address_read(body + start + operation, &number, &offset, &negative) || negative ||
        ((at != probe_at) && ((at + 16ULL) > question->code.size)) || ((number + 1ULL) >= MSQ_VALUED))
    {
        return 0;
    }
    const unsigned long long bound = (kind == 'L') ? question->case_bytes : question->record_bytes;
    const unsigned long long size = msq_access_size(body + start, operation);
    MsqRegisters set;
    MsqRegisters described;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &set, .bytes = EMBED_SIZEOF(set), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &described, .bytes = EMBED_SIZEOF(described), .val = 0);
    MsqValue values[MSQ_VALUED];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = values, .bytes = EMBED_SIZEOF(values), .val = 0);
    for (embed_word place = 0u; (place < listing->count) && (listing->lines[place].offset < at); place += 1u)
    {
        const MsqLine *const line = &listing->lines[place];
        const int probe_line = (line->offset == probe_at);
        if (!probe_line && ((line->offset + 16ULL) > question->code.size))
        {
            return 0;
        }
        const MsqBytes encoding = {probe_line ? question->word : (question->code.bytes + line->offset), 16ULL};
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = encoding.bytes, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = encoding.bytes + 8u, .bytes = 8u);
        const char *const text = probe_line ? probe : line->body;
        embed_word raw_start = 0u;
        (void)msq_first_word(line->raw, &raw_start);
        // the guard of the probe is its field at bits 12 to 15, which reads 7 for PT, the guard that always holds
        const int guarded = probe_line ? (((low >> 12u) & 0xfULL) != 0x7ULL) : (line->raw[raw_start] == '@');
        embed_word line_start = 0u;
        const embed_word line_operation = msq_first_word(text, &line_start);
        char line_space = '\0';
        const char line_kind = msq_access_kind(text + line_start, line_operation, &line_space);
        if (!guarded && (line_kind == kind) && (line_space == space))
        {
            (void)msq_addresses_added(probe_line ? text : line->raw, &set);
            msq_descriptors_encoded(tables, &encoding, &set);
        }
        if (!guarded && (line_kind != '\0') && (line_space == 'G'))
        {
            msq_descriptors_encoded(tables, &encoding, &described);
        }
        unsigned long long to = 0ULL;
        MsqValue given[2];
        const unsigned int given_count = guarded ? 0u : msq_values_given(question, values, text, &to, given);
        MsqRegisters written;
        msq_registers_encoded(tables, low, high, text, &written);
        for (embed_word word = 0u; word < (EMBED_SIZEOF(set.bits) / EMBED_SIZEOF(set.bits[0])); word += 1u)
        {
            set.bits[word] &= ~written.bits[word];
            described.bits[word] &= ~written.bits[word];
        }
        for (unsigned int each = 0u; each < MSQ_VALUED; each += 1u)
        {
            values[each].kind =
                ((written.bits[each / 64u] & (1ULL << (each % 64u))) != 0ULL) ? MSQ_VALUE_UNKNOWN : values[each].kind;
        }
        for (unsigned int each = 0u; each < given_count; each += 1u)
        {
            values[to + each] = given[each];
        }
    }
    MsqRegisters needed;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &needed, .bytes = EMBED_SIZEOF(needed), .val = 0);
    const MsqBytes access = {(at == probe_at) ? question->word : (question->code.bytes + at), 16ULL};
    msq_descriptors_encoded(tables, &access, &needed);
    const int descriptor_held = msq_registers_held(&needed, &described);
    msq_register_add(&needed, number);
    msq_register_add(&needed, number + 1ULL);
    // an access at an offset that is no multiple of its size faults on the part
    const int in_thread = (offset <= bound) && (size <= (bound - offset)) && ((offset % size) == 0ULL) &&
                          msq_registers_held(&needed, &set);
    const MsqValue address = values[number];
    const MsqValue address_high = values[number + 1ULL];
    const unsigned long long last = address.high + offset;
    const int in_shared = (question->shared_bytes != 0ULL) && (space == 'G') && descriptor_held &&
                          (address.kind == MSQ_VALUE_SHARED) && (address_high.kind == MSQ_VALUE_SHARED_HIGH) &&
                          (address_high.low == number) && (last <= question->shared_bytes) &&
                          (size <= (question->shared_bytes - last)) && ((offset % size) == 0ULL) &&
                          ((address.align % size) == 0ULL);
    return in_thread || in_shared;
}
